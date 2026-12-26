#include "meeting/MeetingController.h"
#include <livekit/core/livekit_client.h>
#include <QCoreApplication>
#include <QElapsedTimer>
#include <QThread>
#include <array>
#include <chrono>
#include <functional>
#include <iostream>

static bool waitFor(const std::function<bool()>& condition, const std::function<void()>& tick = {}, int timeout = 15000) {
    QElapsedTimer timer;
    timer.start();
    while (!condition() && timer.elapsed() < timeout) {
        if (tick) tick();
        QCoreApplication::processEvents(QEventLoop::AllEvents, 20);
        QThread::msleep(10);
    }
    return condition();
}
static QString deviceId(const QVariantList& devices, const QString& hint) {
    for (const auto& value : devices) {
        const auto device = value.toMap();
        if (device.value("label").toString().contains(hint, Qt::CaseInsensitive)) return device.value("id").toString();
    }
    return {};
}
static bool connected(MeetingController& c) { return c.connectionState() == "connected"; }
static bool remoteMicrophone(MeetingController& c) {
    auto* model = c.participants();
    for (int row = 0; row < model->rowCount(); ++row) {
        const auto index = model->index(row);
        if (!model->data(index, ParticipantModel::IsLocalRole).toBool() &&
            model->data(index, ParticipantModel::MicrophoneEnabledRole).toBool()) return true;
    }
    return false;
}
int main(int argc, char* argv[]) {
    QCoreApplication app(argc, argv);
    if (qEnvironmentVariable("MEET_TEST_HARDWARE") != "1") {
        std::cout << "SKIP: physical microphone/camera/speaker test requires MEET_TEST_HARDWARE=1 outside the sandbox\n";
        return 77;
    }
    const auto url = qEnvironmentVariable("MEET_TEST_URL");
    const auto tokenA = qEnvironmentVariable("MEET_TEST_TOKEN_A");
    const auto tokenB = qEnvironmentVariable("MEET_TEST_TOKEN_B");
    if (url.isEmpty() || tokenA.isEmpty() || tokenB.isEmpty()) return 77;
    MeetingController publisher, receiver;
    publisher.setAudioPlaybackEnabled(false);
    receiver.setAudioPlaybackEnabled(false);
    publisher.join(url, tokenA); receiver.join(url, tokenB);
    if (qEnvironmentVariable("MEET_TEST_CAMERA_ONLY") == "1") {
        if (!waitFor([&] { return connected(publisher) && connected(receiver); })) return 21;
        if (publisher.cameras().size() < 2) return 77;
        auto id = qEnvironmentVariable("MEET_TEST_CAMERA_DEVICE");
        if (id.isEmpty()) id = publisher.cameras()[1].toMap().value("id").toString();
        publisher.selectDevice("camera", id);
        if (!waitFor([&] { return !publisher.mediaBusy(); }) || publisher.cameraDevice() != id) return 22;
        const auto resolutions = publisher.cameraResolutions();
        if (resolutions.size() < 2) return 77;
        const auto initial = publisher.cameraResolution();
        const auto fps = publisher.cameraFps();
        auto alternative = resolutions.first().toMap().value("id").toString();
        if (alternative == initial) alternative = resolutions.last().toMap().value("id").toString();
        QString lastTrack;
        const auto received = [&](const QString& resolution) {
            QString newTrack;
            if (!waitFor([&] {
                if (publisher.mediaBusy() || !publisher.cameraEnabled() || !publisher.errorMessage().isEmpty()) return false;
                const auto preview = publisher.videoFrames()->get("local-camera");
                if (!preview || QString("%1x%2").arg(preview->width).arg(preview->height) != resolution) return false;
                auto* model = receiver.participants();
                for (int row = 0; row < model->rowCount(); ++row) {
                    const auto sid = model->data(model->index(row), ParticipantModel::VideoTrackRole).toString();
                    if (sid.isEmpty() || sid == lastTrack || !receiver.videoFrames()->get(sid)) continue;
                    newTrack = sid;
                    return true;
                }
                return false;
            })) {
                std::cerr << "Could not change the camera mode. " << publisher.errorMessage().toStdString() << std::endl;
                return false;
            }
            lastTrack = newTrack;
            std::cout << "Preview and remote video received at requested mode "
                      << resolution.toStdString() << " @ " << publisher.cameraFps() << std::endl;
            return true;
        };
        publisher.setCameraEnabled(true);
        if (!received(initial)) return 23;
        if (qEnvironmentVariable("MEET_TEST_CAMERA_HOTPLUG") == "1") {
            auto present = [&] {
                for (const auto& item : publisher.cameras())
                    if (item.toMap().value("id").toString() == id) return true;
                return false;
            };
            std::cout << "Unplug the selected camera now" << std::endl;
            if (!waitFor([&] { return !present() && !publisher.cameraEnabled() &&
                !publisher.videoFrames()->get("local-camera"); }, {}, 40000)) return 28;
            std::cout << "Camera stopped. Reconnect the camera now" << std::endl;
            if (!waitFor(present, {}, 40000) || publisher.cameraEnabled()) return 29;
            std::cout << "Camera detected. Restarting the video track" << std::endl;
            publisher.selectDevice("camera", id);
            if (!waitFor([&] { return !publisher.mediaBusy(); }) || publisher.cameraDevice() != id) return 30;
            publisher.setCameraEnabled(true);
            if (!received(initial)) return 31;
        }
        for (const auto& choice : publisher.cameraRates()) {
            const int otherFps = choice.toMap().value("id").toInt();
            if (otherFps == fps || otherFps > 30) continue;
            publisher.selectCameraMode(initial, otherFps);
            if (!received(initial) || publisher.cameraFps() != otherFps) return 27;
            break;
        }
        publisher.selectCameraMode(alternative, 0);
        if (!received(alternative)) return 24;
        publisher.selectCameraMode(initial, fps);
        if (!received(initial) || publisher.cameraFps() != fps) return 25;
        publisher.leave();
        receiver.leave();
        return waitFor([&] { return publisher.connectionState() == "disconnected" &&
                                    receiver.connectionState() == "disconnected"; }) ? 0 : 26;
    }
    if (!waitFor([&] { return connected(publisher) && connected(receiver) &&
        publisher.audioInputs().size() > 1 && receiver.audioOutputs().size() > 1; })) return 1;
    const auto input = qEnvironmentVariable("MEET_TEST_INPUT_DEVICE").isEmpty()
        ? deviceId(publisher.audioInputs(), "USB Microphone") : qEnvironmentVariable("MEET_TEST_INPUT_DEVICE");
    const auto output = qEnvironmentVariable("MEET_TEST_OUTPUT_DEVICE").isEmpty()
        ? deviceId(receiver.audioOutputs(), "USBAudio2.0") : qEnvironmentVariable("MEET_TEST_OUTPUT_DEVICE");
    if (input.isEmpty() || output.isEmpty()) {
        std::cerr << "Required USB microphone/speaker not found; pass explicit hardware device IDs\n";
        return 2;
    }
    publisher.selectDevice("input", input);
    if (!waitFor([&] { return !publisher.mediaBusy(); }) || !publisher.errorMessage().isEmpty()) return 3;
    receiver.selectDevice("output", output);
    if (!waitFor([&] { return !receiver.mediaBusy(); }) || !receiver.errorMessage().isEmpty()) return 4;
    for (int cycle = 0; cycle < 2; ++cycle) {
        publisher.setMicrophoneEnabled(true);
        if (!waitFor([&] { return !publisher.mediaBusy() && publisher.microphoneEnabled() && remoteMicrophone(receiver); })) {
            std::cerr << "Microphone capture/publication did not become active\n";
            return 5;
        }
        publisher.selectDevice("input", input);
        if (!waitFor([&] { return !publisher.mediaBusy(); }) || !publisher.errorMessage().isEmpty()) return 6;
        publisher.setMicrophoneEnabled(false);
        if (!waitFor([&] { return !publisher.mediaBusy() && !publisher.microphoneEnabled() && !remoteMicrophone(receiver); })) return 7;
    }
    if (publisher.cameras().size() > 1) {
        auto camera = qEnvironmentVariable("MEET_TEST_CAMERA_DEVICE");
        if (camera.isEmpty()) camera = publisher.cameras().at(1).toMap().value("id").toString();
        publisher.selectDevice("camera", camera);
        if (!waitFor([&] { return !publisher.mediaBusy(); }) || !publisher.errorMessage().isEmpty()) return 8;
        publisher.setCameraEnabled(true);
        if (!waitFor([&] {
            if (publisher.mediaBusy() || !publisher.cameraEnabled() || !publisher.videoFrames()->get("local-camera")) return false;
            for (int row = 0; row < receiver.participants()->rowCount(); ++row) {
                const auto index = receiver.participants()->index(row);
                if (receiver.participants()->data(index, ParticipantModel::IsLocalRole).toBool()) continue;
                const auto sid = receiver.participants()->data(index, ParticipantModel::VideoTrackRole).toString();
                if (receiver.videoFrames()->get(sid)) return true;
            }
            return false;
        })) { std::cerr << "Camera local/remote frames did not arrive\n"; return 9; }
        publisher.selectDevice("camera", camera);
        if (!waitFor([&] { return !publisher.mediaBusy(); }) || !publisher.errorMessage().isEmpty()) return 10;
        publisher.setCameraEnabled(false);
        if (!waitFor([&] { return !publisher.mediaBusy() && !publisher.cameraEnabled() &&
            !publisher.videoFrames()->get("local-camera"); })) return 11;
        std::cout << "Physical camera preview, remote frames, switching and stop passed\n";
    } else std::cout << "Camera portion skipped: no camera connected\n";
    publisher.setMicrophoneEnabled(true);
    if (!waitFor([&] { return publisher.microphoneEnabled() && !publisher.mediaBusy(); })) return 12;
    publisher.leave();
    if (!waitFor([&] { return publisher.connectionState() == "disconnected" && !publisher.microphoneEnabled(); })) return 13;
    receiver.leave();
    if (!waitFor([&] { return receiver.connectionState() == "disconnected"; })) return 14;
    // Play digital silence through the selected real output. No acoustic quality
    // measurement or audible test noise; DTX is disabled so RTP/playback are exercised.
    receiver.setAudioPlaybackEnabled(true);
    receiver.join(url, tokenB);
    if (!waitFor([&] { return connected(receiver); })) return 15;
    struct Runtime {
        Runtime() { livekit::core::Init(); }
        ~Runtime() { livekit::core::Destroy(); }
    } runtime;
    auto room = livekit::core::CreateRoomUnique();
    auto options = livekit::core::default_room_connect_options(); options.auto_subscribe = false;
    auto endpoint = url; endpoint.replace("ws://", "http://"); endpoint.replace("wss://", "https://");
    while (endpoint.endsWith('/')) endpoint.chop(1);
    if (!endpoint.endsWith("/rtc")) endpoint += "/rtc";
    if (!room->Connect(endpoint.toStdString(), tokenA.toStdString(), options) ||
        !waitFor([&] { return room->IsConnected(); })) return 16;
    auto source = livekit::core::CreateAudioSourceUnique({}, 48000, 1, 100);
    auto track = room->GetLocalParticipant()->CreateLocalAudioTrackUnique("silent-playback-test", source.get());
    struct Disconnect {
        livekit::core::RoomInterface& room;
        ~Disconnect() { room.Disconnect(); }
    } disconnect{*room};
    livekit::core::TrackPublishOptions publish;
    publish.source = livekit::core::TrackSource::Microphone; publish.dtx = false;
    if (!room->GetLocalParticipant()->PublishTrack(track.get(), publish)) return 17;
    std::array<short, 480> silence{};
    if (!waitFor([&] { return receiver.playedAudioFrames() > 20; }, [&] {
        source->CaptureFrame(silence.data(), 48000, 1, silence.size());
    })) { std::cerr << "Silent PCM did not reach physical playback\n"; return 18; }
    room->GetLocalParticipant()->UnpublishTrack(track.get());
    receiver.setAudioPlaybackEnabled(false);
    if (!waitFor([&] { return !receiver.mediaBusy() && !receiver.audioPlaybackEnabled(); })) return 19;
    receiver.leave();
    if (!waitFor([&] { return receiver.connectionState() == "disconnected"; })) return 20;
    std::cout << "Physical microphone lifecycle and silent speaker playback passed\n";
    return 0;
}
