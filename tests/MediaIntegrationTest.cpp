#include "meeting/MeetingController.h"
#include <livekit/core/livekit_client.h>
#include <QCoreApplication>
#include <QElapsedTimer>
#include <QThread>
#include <QJsonDocument>
#include <QJsonObject>
#include <QJsonArray>
#include <chrono>
#include <algorithm>
#include <functional>
#include <iostream>

static bool waitFor(const std::function<bool()>& condition, const std::function<void()>& tick = {}, int timeout = 15000) {
    QElapsedTimer timer;
    timer.start();
    while (!condition() && timer.elapsed() < timeout) {
        if (tick) tick();
        QCoreApplication::processEvents(QEventLoop::AllEvents, 20);
        QThread::msleep(20);
    }
    return condition();
}
struct Runtime {
    Runtime() { livekit::core::Init(); }
    ~Runtime() { livekit::core::Destroy(); }
};
int main(int argc, char* argv[]) {
    QCoreApplication app(argc, argv);
    const auto url = qEnvironmentVariable("MEET_TEST_URL");
    const auto a = qEnvironmentVariable("MEET_TEST_TOKEN_A");
    const auto b = qEnvironmentVariable("MEET_TEST_TOKEN_B");
    if (url.isEmpty() || a.isEmpty() || b.isEmpty()) return 77;
    Runtime runtime;
    MeetingController receiver;
    receiver.setAudioPlaybackEnabled(false);
    receiver.join(url, b);
    auto room = livekit::core::CreateRoomUnique();
    auto options = livekit::core::default_room_connect_options();
    options.auto_subscribe = false;
    auto endpoint = url;
    endpoint.replace("ws://", "http://");
    endpoint.replace("wss://", "https://");
    while (endpoint.endsWith('/')) endpoint.chop(1);
    if (!endpoint.endsWith("/rtc")) endpoint += "/rtc";
    if (!room->Connect(endpoint.toStdString(), a.toStdString(), options)) return 1;
    if (!waitFor([&] { return room->IsConnected() && receiver.connectionState() == "connected"; })) return 2;
    auto source = livekit::core::CreateVideoSourceUnique();
    livekit::core::VideoFrame frame;
    frame.width = 64; frame.height = 48;
    frame.data.resize(64 * 48 * 3 / 2);
    std::fill_n(frame.data.begin(), 64 * 48, 82);
    std::fill_n(frame.data.begin() + 64 * 48, 64 * 48 / 4, 90);
    std::fill_n(frame.data.begin() + 64 * 48 * 5 / 4, 64 * 48 / 4, 240);
    const auto feed = [&] {
        frame.timestamp_us = std::chrono::duration_cast<std::chrono::microseconds>(
            std::chrono::steady_clock::now().time_since_epoch()).count();
        source->CaptureFrame(frame);
    };
    feed();
    auto track = room->GetLocalParticipant()->CreateLocalVideoTrackUnique("synthetic-camera", source.get());
    auto sharedScreen = room->GetLocalParticipant()->CreateLocalVideoTrackUnique("synthetic-screen", source.get());
    struct DisconnectBeforeTrackDestruction {
        livekit::core::RoomInterface& room;
        ~DisconnectBeforeTrackDestruction() { room.Disconnect(); }
    } disconnect{*room};
    livekit::core::TrackPublishOptions publish;
    publish.source = livekit::core::TrackSource::Camera;
    publish.simulcast = false;
    QString videoId;
    const auto received = [&] {
        for (int row = 0; row < receiver.participants()->rowCount(); ++row) {
            const auto index = receiver.participants()->index(row);
            if (receiver.participants()->data(index, ParticipantModel::IsLocalRole).toBool()) continue;
            videoId = receiver.participants()->data(index, ParticipantModel::VideoTrackRole).toString();
            auto pixels = receiver.videoFrames()->get(videoId);
            if (pixels && pixels->width == 64 && pixels->height == 48 &&
                static_cast<unsigned char>(pixels->rgba[0]) > 220 &&
                static_cast<unsigned char>(pixels->rgba[1]) < 30) return true;
        }
        return false;
    };
    for (int cycle = 0; cycle < 2; ++cycle) {
        if (!room->GetLocalParticipant()->PublishTrack(track.get(), publish)) return 3;
        if (!waitFor(received, feed)) {
            std::cerr << "Remote camera frames did not reach the Qt frame store\n";
            return 4;
        }
        const auto previous = videoId;
        if (!room->GetLocalParticipant()->UnpublishTrack(track.get(), false)) return 5;
        if (!waitFor([&] { return !receiver.videoFrames()->get(previous); })) return 6;
    }
    if (!room->GetLocalParticipant()->PublishTrack(track.get(), publish)) return 10;
    if (!waitFor(received, feed)) return 11;
    if (!waitFor([&] {
        const auto summary = receiver.roomStatistics();
        if (summary.value("sid").toString().isEmpty() || summary.value("participants").toInt() != 2 ||
            summary.value("downloadBps").toDouble() <= 0 || summary.value("uploadBps").toDouble() != 0) return false;
        for (int row = 0; row < receiver.participants()->rowCount(); ++row) {
            const auto index = receiver.participants()->index(row);
            if (receiver.participants()->data(index, ParticipantModel::IsLocalRole).toBool()) continue;
            const auto tracks = receiver.participants()->data(index, ParticipantModel::RtcTracksRole).toList();
            for (const auto& value : tracks) {
                const auto streams = value.toMap().value("streams").toList();
                for (const auto& stream : streams) {
                    const auto stats = stream.toMap();
                    if (stats.value("bitrateBps").toDouble() > 0 && !stats.value("codec").toString().isEmpty() &&
                        stats.value("resolution").toString() == QString::fromUtf8("64 × 48")) return true;
                }
            }
        }
        return false;
    }, feed)) {
        std::cerr << "Live RTP diagnostics or room bandwidth did not become available\n";
        std::cerr << QJsonDocument(QJsonObject::fromVariantMap(receiver.roomStatistics())).toJson().constData();
        for (int row = 0; row < receiver.participants()->rowCount(); ++row)
            std::cerr << QJsonDocument(QJsonArray::fromVariantList(receiver.participants()->data(
                receiver.participants()->index(row), ParticipantModel::RtcTracksRole).toList())).toJson().constData();
        return 16;
    }
    const auto cameraId = videoId;
    publish.source = livekit::core::TrackSource::ScreenShare;
    if (!room->GetLocalParticipant()->PublishTrack(sharedScreen.get(), publish)) return 12;
    if (!waitFor([&] {
        return receiver.screenShares().size() == 1 && !receiver.activeScreenTrack().isEmpty() &&
               bool(receiver.videoFrames()->get(receiver.activeScreenTrack()));
    }, feed)) return 13;
    const auto screenId = receiver.activeScreenTrack();
    if (screenId == cameraId || !receiver.videoFrames()->get(cameraId)) return 14;
    if (!room->GetLocalParticipant()->UnpublishTrack(sharedScreen.get(), false) ||
        !waitFor([&] { return receiver.screenShares().isEmpty() && receiver.activeScreenTrack().isEmpty() &&
            !receiver.videoFrames()->get(screenId); }, feed) || !receiver.videoFrames()->get(cameraId)) return 15;
    room->GetLocalParticipant()->UnpublishTrack(track.get(), false);
    receiver.selectDevice("camera", "missing-test-device");
    if (!waitFor([&] { return !receiver.mediaBusy() && !receiver.errorMessage().isEmpty(); })) return 7;
    if (receiver.cameraEnabled() || receiver.microphoneEnabled()) return 8;
    receiver.leave();
    if (!waitFor([&] { return receiver.connectionState() == "disconnected"; })) return 9;
    if (!receiver.roomStatistics().isEmpty() || receiver.participants()->rowCount() != 0) return 17;
    sharedScreen.reset(); track.reset(); source.reset(); room->Disconnect();
    std::cout << "Camera and screen publication, decoding, Qt delivery, simultaneous tracks and cleanup passed\n";
    return 0;
}
