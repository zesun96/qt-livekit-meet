#include "LiveKitSession.h"
#include "RtcStatistics.h"
#include "DeviceRouting.h"
#include <QElapsedTimer>
#include <QTimer>
#include <functional>
#include <memory>
#include <optional>
#include <map>
#include <set>
#include <algorithm>
#ifdef MEET_WITH_LIVEKIT
#include <livekit/core/livekit_client.h>
#include <media_capture/camera_capture.h>
#if !defined(Q_OS_ANDROID) && !defined(Q_OS_IOS)
#include <media_capture/camera_device.h>
#endif
#ifdef Q_OS_ANDROID
#include "platform/AndroidCamera.h"
#endif
#include <media_capture/screen_capture.h>
#include <media_capture/screen_source.h>
#ifdef Q_OS_WIN
#define NOMINMAX
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#endif

namespace {
int qualityBars(livekit::core::ConnectionQuality quality) {
    using Quality = livekit::core::ConnectionQuality;
    switch (quality) {
    case Quality::Lost: return 0;
    case Quality::Poor: return 1;
    case Quality::Good: return 3;
    case Quality::Excellent: return 4;
    default: return -1;
    }
}
QString sourceName(livekit::core::TrackSource source) {
    using Source = livekit::core::TrackSource;
    switch (source) {
    case Source::Microphone: return QStringLiteral("Microphone");
    case Source::Camera: return QStringLiteral("Camera");
    case Source::ScreenShare: return QStringLiteral("Screen share");
    case Source::ScreenShareAudio: return QStringLiteral("Screen audio");
    default: return QStringLiteral("Unknown source");
    }
}
std::vector<media_capture::ScreenSourceInfo> screenSourcesWithTitles() {
    auto sources = media_capture::EnumerateScreenSources();
#ifdef Q_OS_WIN
    // ScreenCaptureLite lowercases ANSI titles and leaves this process's
    // titles empty. Read Unicode captions without waiting indefinitely on UI threads.
    for (auto& source : sources) {
        if (source.kind != media_capture::ScreenSourceKind::Window) continue;
        bool ok = false;
        const auto id = QString::fromStdString(source.id).mid(7).toULongLong(&ok);
        if (!ok) continue;
        const auto window = reinterpret_cast<HWND>(static_cast<uintptr_t>(id));
        std::array<wchar_t, 512> title{};
        DWORD process = 0;
        GetWindowThreadProcessId(window, &process);
        if (process == GetCurrentProcessId()) {
            DWORD_PTR length = 0;
            SendMessageTimeoutW(window, WM_GETTEXT, title.size(), reinterpret_cast<LPARAM>(title.data()),
                                SMTO_ABORTIFHUNG | SMTO_BLOCK, 50, &length);
        } else GetWindowTextW(window, title.data(), static_cast<int>(title.size()));
        title.back() = L'\0';
        const auto label = QString::fromWCharArray(title.data()).trimmed();
        if (!label.isEmpty()) source.label = label.toStdString();
        else source.label = "Window " + std::to_string(id);
    }
#endif
    return sources;
}
std::optional<MeetingChatMessage> copyChat(const livekit::core::ChatMessage& message) {
    if (message.message.size() > ChatModel::MaxMessageBytes || message.id.size() > 256 ||
        message.participant_identity.size() > 512) return std::nullopt;
    return MeetingChatMessage{QString::fromStdString(message.id),
        QString::fromStdString(message.participant_identity), {}, QString::fromStdString(message.message),
        message.timestamp, message.edit_timestamp.value_or(0), message.deleted, false};
}
}
#endif

// Room operations and teardown run on one worker. SDK pointers never cross
// into QML; immutable snapshots are posted to the owning Qt thread by value.
struct LiveKitSession::Backend final : QObject {
    explicit Backend(LiveKitSession* session) : owner(session), timer(new QTimer(this)), videoTimer(new QTimer(this)) {
        timer->setInterval(100);
        connect(timer, &QTimer::timeout, this, [this] { refresh(); });
        videoTimer->setInterval(33);
        connect(videoTimer, &QTimer::timeout, this, [this] { readVideo(); });
    }
    void post(std::function<void()> action) {
        auto* session = owner;
        const auto generation = epoch;
        QMetaObject::invokeMethod(session, [session, generation, action = std::move(action)] {
            if (session->m_generation == generation) action();
        }, Qt::QueuedConnection);
    }
    void report(State state, const QString& error = {}) {
        auto* session = owner;
        post([session, state, error] {
            session->setState(state);
            if (!error.isEmpty()) emit session->errorOccurred(error);
        });
    }
    void cleanup() {
        timer->stop();
        videoTimer->stop();
#ifdef MEET_WITH_LIVEKIT
        if (microphone) microphone->Stop();
        if (camera) camera->Stop();
        if (screen) screen->Stop();
        for (auto& [sid, stream] : streams) stream->Close();
        streams.clear();
        if (room) {
            room->RemoveEventListener();
            room->Disconnect();
        }
        listener.reset();
        camera.reset();
        cameraTrack.reset();
        cameraSource.reset();
        microphoneTrack.reset();
        microphone.reset();
        screen.reset();
        screenTrack.reset();
        screenSource.reset();
        room.reset();
#endif
        media.microphone = false;
        media.camera = false;
        media.canPublishMicrophone = false;
        media.canPublishCamera = false;
        media.canSendChat = false;
        media.canPublishScreen = false;
        media.screenSharing = false;
        media.screenPending = false;
        screenSourceId.clear();
        screenProbe.invalidate();
        deviceProbe.invalidate();
        outputRoute.clear();
        deviceSnapshot.clear();
#ifdef LKC_HAS_MEDIA_DEVICE_MONITOR
        deviceMonitor = {};
#endif
        statisticsClock.invalidate();
        statistics.reset();
        participantStatistics.clear();
        owner->m_videoFrames.clear();
    }
    void shutdown() {
        cleanup();
#ifdef MEET_WITH_LIVEKIT
        if (initialized) {
            livekit::core::Destroy();
            initialized = false;
        }
#endif
    }
    void start(quint64 generation, const QString& url, const QString& token) {
        cleanup();
        epoch = generation;
        owner->m_playedAudioFrames.store(0);
#ifdef MEET_WITH_LIVEKIT
        try {
            if (!initialized) initialized = livekit::core::Init();
            if (!initialized) {
                report(State::Failed, tr("Could not initialize LiveKit."));
                return;
            }
            room = livekit::core::CreateRoomUnique();
            if (!room) {
                report(State::Failed, tr("Could not create a LiveKit room."));
                return;
            }
            listener = std::make_unique<Listener>(owner, epoch);
            room->AddEventListener(listener.get());
            auto options = livekit::core::default_room_connect_options();
            // Subscribe explicitly so audio reception can be disabled without opening a speaker.
            options.auto_subscribe = false;
            options.join_retries = 0;
            connectedOnce = false;
            elapsed.start();
            if (!room->Connect(url.toStdString(), token.toStdString(), options)) {
                cleanup();
                report(State::Failed, tr("Could not join. Check the server URL and participant token."));
                return;
            }
            room->SetSpeakerMuted(!media.playback);
            if (!media.outputDevice.isEmpty()) room->SetAudioOutputDevice(media.outputDevice.toStdString());
            enumerateDevices();
            timer->start();
            videoTimer->start();
            refresh();
        } catch (...) {
            // Exceptions can include request details; never surface credentials.
            cleanup();
            report(State::Failed, tr("Could not join. Check the server URL and participant token."));
        }
#else
        Q_UNUSED(url);
        Q_UNUSED(token);
        report(State::Failed, tr("This build has no LiveKit support. Build with MEET_WITH_LIVEKIT=ON."));
#endif
    }
    void refresh() {
#ifdef MEET_WITH_LIVEKIT
        if (!room) return;
        using SdkState = livekit::core::RoomState;
        const auto state = room->State();
        if (state == SdkState::Failed || state == SdkState::Disconnected ||
            (!connectedOnce && elapsed.elapsed() > 20000)) {
            const int reason = static_cast<int>(room->LastDisconnectReason());
            cleanup();
            report(State::Failed, tr("Meeting disconnected (reason %1). You can join again.").arg(reason));
            return;
        }
        if (state == SdkState::Connected) connectedOnce = true;
        if (state != SdkState::Connected && state != SdkState::Reconnecting) return;
#if !defined(Q_OS_ANDROID) && !defined(Q_OS_IOS)
        if (state == SdkState::Connected && (!deviceProbe.isValid() || deviceProbe.elapsed() >= 2000)) {
            deviceProbe.start();
            try {
                enumerateDevices(true);
            } catch (...) {
                // A transient enumeration failure leaves the last known routing intact.
            }
        }
#endif
        if (media.screenPending && state == SdkState::Connected) {
            QString error;
            if (!screen->IsRunning() || screenProbe.elapsed() > 120000) {
                screenEnabled(false, {});
                error = tr("Screen selection was cancelled or unavailable.");
            } else if (screenSource->Width()) {
                error = publishScreen(screenSourceId);
            }
            if (!error.isEmpty()) {
                auto* session = owner;
                post([session, error] { emit session->errorOccurred(error); });
            }
        }
        bool screenUnavailable = media.screenSharing && screen && !screen->IsRunning();
        if (media.screenSharing && screenProbe.isValid() && screenProbe.elapsed() >= 500) {
            screenProbe.restart();
            const auto available = media_capture::EnumerateScreenSources();
            screenUnavailable = screenUnavailable || std::none_of(available.begin(), available.end(), [&](const auto& source) {
                return QString::fromStdString(source.id) == screenSourceId;
            });
        }
        if (screenUnavailable) {
            screenEnabled(false, {});
            auto* session = owner;
            post([session] { emit session->errorOccurred(tr("Screen sharing stopped because the selected source is unavailable.")); });
        }
        owner->m_playedAudioFrames.store(room->GetAudioPlaybackStats().played_frames);
        report(state == SdkState::Connected ? State::Connected : State::Reconnecting);
        QList<MeetingParticipant> participants;
        const auto local = room->GetLocalParticipantSnapshot();
        auto remotes = room->GetRemoteParticipantSnapshots();
        // Use the same identity rules as the grid. SDK snapshots can contain
        // a self entry or repeated identities while participant updates settle.
        std::set<std::string> identities{local.identity};
        std::erase_if(remotes, [&](const auto& remote) {
            return remote.identity.empty() || !identities.insert(remote.identity).second;
        });
        if (state == SdkState::Connected) {
            if (!statisticsClock.isValid() || statisticsClock.elapsed() >= 1000) {
                statisticsClock.start();
                updateStatistics(local, remotes);
            }
        } else {
            statisticsClock.invalidate();
            statistics.reset();
            participantStatistics.clear();
        }
        media.canPublishMicrophone = allowed(livekit::core::TrackSource::Microphone);
        media.canPublishCamera = allowed(livekit::core::TrackSource::Camera);
        media.canSendChat = local.permissions.can_publish_data;
        media.canPublishScreen = allowed(livekit::core::TrackSource::ScreenShare);
        participants.append({QString::fromStdString(local.identity), QString::fromStdString(local.name),
                             true, local.speaking, media.microphone, media.camera,
                             media.camera ? QStringLiteral("local-camera") : QString{},
                             media.screenSharing, media.screenSharing ? QStringLiteral("local-screen") : QString{}});
        participants.last().sid = QString::fromStdString(local.sid);
        participants.last().connectionQuality = qualityBars(local.connection_quality);
        participants.last().rtcTracks = participantStatistics.value(QString::fromStdString(local.identity));
        std::set<QString> liveVideo;
        for (const auto& remote : remotes) {
            MeetingParticipant entry{QString::fromStdString(remote.identity),
                                     QString::fromStdString(remote.name), false, remote.speaking};
            entry.sid = QString::fromStdString(remote.sid);
            entry.connectionQuality = qualityBars(remote.connection_quality);
            entry.rtcTracks = participantStatistics.value(entry.identity);
            for (const auto& publication : remote.publications) {
                using namespace livekit::core;
                const bool cameraVideo = publication.kind == TrackKind::Video && publication.source == TrackSource::Camera;
                const bool screenVideo = publication.kind == TrackKind::Video && publication.source == TrackSource::ScreenShare;
                const bool wantVideo = cameraVideo || screenVideo;
                const bool wantAudio = publication.kind == TrackKind::Audio && media.playback;
                const bool want = (wantVideo || wantAudio) && publication.subscription_allowed;
                const bool requested = publication.subscription_status != TrackSubscriptionStatus::Unsubscribed;
                if (want != requested && state == SdkState::Connected) {
                    room->SetRemoteTrackSubscribed(remote.sid, publication.sid, want);
                }
                if (publication.source == TrackSource::Microphone && !publication.muted) entry.microphoneEnabled = true;
                if (!wantVideo || publication.muted) continue;
                if (cameraVideo) entry.cameraEnabled = true;
                if (screenVideo) entry.screenSharing = true;
                if (!publication.subscribed_track) continue;
                const auto videoSid = QString::fromStdString(publication.sid);
                if (cameraVideo) entry.videoTrack = videoSid;
                if (screenVideo) entry.screenTrack = videoSid;
                liveVideo.insert(videoSid);
                auto existing = streams.find(videoSid);
                if (existing != streams.end() && existing->second->IsClosed()) {
                    streams.erase(existing);
                    owner->m_videoFrames.remove(videoSid);
                }
                if (!streams.contains(videoSid)) {
                    if (auto stream = room->CreateVideoStream(remote.identity, publication.sid, {1})) {
                        streams.emplace(videoSid, std::move(stream));
                    }
                }
            }
            participants.append(entry);
        }
        for (auto it = streams.begin(); it != streams.end();) {
            if (!liveVideo.contains(it->first)) {
                it->second->Close();
                owner->m_videoFrames.remove(it->first);
                it = streams.erase(it);
            } else ++it;
        }
        reportMedia();
        const auto name = QString::fromStdString(room->Name());
        auto* session = owner;
        const auto localIdentity = QString::fromStdString(local.identity);
        post([session, name, participants, localIdentity] {
            session->m_localIdentity = localIdentity;
            emit session->participantsChanged(name, participants);
        });
#endif
    }
    void reportMedia() {
        auto* session = owner;
        const auto value = media;
        post([session, value] {
            if (session->m_media == value) return;
            session->m_media = value;
            emit session->mediaChanged();
        });
    }
    CameraModes modesFor(const QString& cameraId) const {
        CameraModes modes;
#if defined(MEDIA_CAPTURE_HAS_CAMERA_MODES) && !defined(__APPLE__) && !defined(__ANDROID__)
        for (const auto& mode : media_capture::EnumerateCameraModes(cameraId.toStdString()))
            modes.add({int(mode.width), int(mode.height), int(mode.frames_per_second)});
#else
        Q_UNUSED(cameraId);
#endif
        return modes;
    }
    void enumerateDevices(bool polling = false) {
        QVariantList inputs{{QVariantMap{{"id", ""}, {"label", tr("System default")}}}};
        QVariantList outputs = inputs, cameras = inputs;
#if defined(Q_OS_ANDROID) || defined(Q_OS_IOS)
        // A flip cycles through physical cameras only.
        cameras.clear();
#endif
#ifdef MEET_WITH_LIVEKIT
#ifdef LKC_HAS_MEDIA_DEVICE_MONITOR
        if (!deviceMonitor.Poll() && polling) return;
        const auto& devices = deviceMonitor.Devices();
#else
        const auto devices = livekit::core::EnumerateMediaDevices();
#endif
        for (const auto& device : devices) {
            QVariantMap item{{"id", QString::fromStdString(device.id)},
                             {"label", QString::fromStdString(device.label)}, {"default", device.is_default}};
            using Kind = livekit::core::MediaDeviceKind;
            if (device.kind == Kind::AudioInput) inputs.append(item);
            else if (device.kind == Kind::AudioOutput) outputs.append(item);
            else cameras.append(item);
        }
#endif
        const QVariantList snapshot{QVariant(inputs), QVariant(outputs), QVariant(cameras)};
        if (polling && deviceSnapshot == snapshot) return;
#if defined(MEET_WITH_LIVEKIT) && !defined(Q_OS_ANDROID) && !defined(Q_OS_IOS)
        if (room) routeDevices(inputs, outputs, cameras);
#endif
        deviceSnapshot = snapshot;
        auto* session = owner;
        if (!media.camera) {
            media.cameraModes = cameras.size() > 1 ? modesFor(media.cameraDevice) : CameraModes{};
            media.setting = media.cameraModes.preferred(media.setting);
        }
        post([session, inputs, outputs, cameras] {
            session->m_audioInputs = inputs;
            session->m_audioOutputs = outputs;
            session->m_cameras = cameras;
            emit session->devicesChanged();
        });
    }
#if defined(MEET_WITH_LIVEKIT) && !defined(Q_OS_ANDROID) && !defined(Q_OS_IOS)
    void routeDevices(const QVariantList& inputs, const QVariantList& outputs, const QVariantList& cameras) {
        const auto mic = deviceRoute(inputs, media.inputDevice);
        const auto video = deviceRoute(cameras, media.cameraDevice);
        const auto speaker = deviceRoute(outputs, media.outputDevice);
        QStringList warnings;
        if (mic.lostSelection) media.inputDevice.clear();
        if (video.lostSelection) media.cameraDevice.clear();
        if (speaker.lostSelection) media.outputDevice.clear();
        if (media.microphone && microphone) {
            if (mic.lostSelection || mic.target.isEmpty() ||
                (microphone->DeviceId() != mic.target.toStdString() && !microphone->SwitchDevice(mic.target.toStdString()))) {
                const auto error = microphoneEnabled(false);
                warnings << (error.isEmpty() ? tr("Microphone disconnected. Turn it on to resume.") : error);
            }
        }
        if (media.camera && camera && (video.lostSelection || video.target.isEmpty() ||
            std::none_of(cameras.begin(), cameras.end(), [&](const auto& entry) {
                return entry.toMap().value("id").toString().toStdString() == camera->DeviceId();
            }))) {
            const auto error = cameraEnabled(false);
            warnings << (error.isEmpty() ? tr("Camera disconnected. Turn it on to resume.") : error);
        }
        if (speaker.target != outputRoute) {
            if (speaker.target.isEmpty() || room->SetAudioOutputDevice(speaker.target.toStdString()))
                outputRoute = speaker.target;
            else warnings << tr("Could not switch to the available speaker.");
        }
        if (!warnings.isEmpty()) {
            auto* session = owner;
            post([session, warnings] { emit session->errorOccurred(warnings.join(" ")); });
        }
    }
#endif
    void readVideo() {
#ifdef MEET_WITH_LIVEKIT
        for (auto& [sid, stream] : streams) {
            livekit::core::VideoFrame frame;
            if (!stream->TryRead(frame)) continue;
            if (frame.format != livekit::core::VideoBufferType::I420) continue;
            const auto w = frame.width, h = frame.height;
            const size_t y = size_t(w) * h, chroma = size_t((w + 1) / 2) * ((h + 1) / 2);
            std::array<VideoPlane, 3> planes{{{0, w}, {y, (w + 1) / 2}, {y + chroma, (w + 1) / 2}}};
            if (frame.planes.size() == 3) {
                for (int i = 0; i < 3; ++i) planes[i] = {frame.planes[i].offset, frame.planes[i].stride};
            } else if (!frame.planes.empty()) continue;
            owner->m_videoFrames.put(sid, convertI420(frame.data, w, h, planes, int(frame.rotation)));
        }
#endif
    }
#ifdef MEET_WITH_LIVEKIT
    void updateStatistics(const livekit::core::LocalParticipantSnapshot& local,
                          const std::vector<livekit::core::RemoteParticipantSnapshot>& remotes) {
        using namespace livekit::core;
        statistics.beginSample();
        participantStatistics.clear();
        double upload = 0, download = 0;
        bool uploadReady = true, downloadReady = true;
        int published = 0, subscribed = 0;
        const auto streamsFor = [&](const QString& sid, const RTCStatsSnapshot& snapshot, bool receiving) {
            QVariantList streams;
            for (const auto& stream : snapshot.streams) {
                if (stream.direction != (receiving ? RTCStatsDirection::Receive : RTCStatsDirection::Send)) continue;
                const auto rates = statistics.sample(sid, QString::fromStdString(stream.id),
                    {stream.timestamp_ms, stream.bytes, stream.packets, stream.packets_lost}, receiving);
                QVariantMap item{{"id", QString::fromStdString(stream.id)}, {"rid", QString::fromStdString(stream.rid)},
                    {"codec", QString::fromStdString(stream.codec_mime_type)},
                    {"implementation", QString::fromStdString(stream.codec_implementation)},
                    {"limitation", QString::fromStdString(stream.quality_limitation_reason)},
                    {"bytes", QVariant::fromValue(stream.bytes)}, {"packets", QVariant::fromValue(stream.packets)},
                    {"frames", QVariant::fromValue(stream.frames)}, {"framesDropped", QVariant::fromValue(stream.frames_dropped)},
                    {"nack", QVariant::fromValue(stream.nack_count)}, {"pli", QVariant::fromValue(stream.pli_count)},
                    {"fir", QVariant::fromValue(stream.fir_count)},
                    {"concealedSamples", QVariant::fromValue(stream.concealed_samples)}};
                if (receiving) item.insert("packetsLost", QVariant::fromValue(stream.packets_lost));
                if (rates.bitrateBps) item.insert("bitrateBps", *rates.bitrateBps);
                if (rates.lossPercent) item.insert("lossPercent", *rates.lossPercent);
                if (stream.round_trip_time_seconds) item.insert("rttMs", *stream.round_trip_time_seconds * 1000);
                if (stream.jitter_seconds) item.insert("jitterMs", *stream.jitter_seconds * 1000);
                if (stream.audio_level) item.insert("audioLevel", *stream.audio_level);
                if (stream.frame_width && stream.frame_height)
                    item.insert("resolution", QStringLiteral("%1 × %2").arg(stream.frame_width).arg(stream.frame_height));
                if (stream.frames_per_second > 0) item.insert("fps", stream.frames_per_second);
                streams.append(item);
                if (receiving) {
                    downloadReady = downloadReady && rates.bitrateBps.has_value();
                    download += rates.bitrateBps.value_or(0);
                } else {
                    uploadReady = uploadReady && rates.bitrateBps.has_value();
                    upload += rates.bitrateBps.value_or(0);
                }
            }
            if (streams.isEmpty()) {
                if (receiving) downloadReady = false;
                else uploadReady = false;
            }
            return streams;
        };
        QVariantList localTracks;
        for (auto* track : {microphoneTrack.get(), cameraTrack.get(), screenTrack.get()}) {
            if (!track) continue;
            ++published;
            const auto sid = QString::fromStdString(track->Sid());
            localTracks.append(QVariantMap{{"sid", sid}, {"source", sourceName(track->Source())},
                {"kind", track->Kind() == TrackKind::Video ? "video" : "audio"}, {"direction", "send"},
                {"status", "Published"}, {"streams", streamsFor(sid, track->GetRTCStatsSnapshot(), false)}});
        }
        participantStatistics.insert(QString::fromStdString(local.identity), localTracks);
        for (const auto& remote : remotes) {
            QVariantList tracks;
            for (const auto& publication : remote.publications) {
                const auto sid = QString::fromStdString(publication.sid);
                QString status = tr("Not subscribed");
                QVariantList streams;
                if (!publication.subscription_allowed) status = tr("Subscription not allowed");
                else if (publication.subscription_error) status = tr("Subscription failed");
                else if (publication.subscription_status == TrackSubscriptionStatus::Desired) status = tr("Subscribing");
                if (publication.subscribed_track) {
                    ++subscribed;
                    status = publication.subscribed_track->stream_state == TrackStreamState::Paused ? tr("Paused") : tr("Subscribed");
                    streams = streamsFor(sid, publication.subscribed_track->rtc_stats, true);
                }
                if (publication.muted) status = tr("Muted");
                tracks.append(QVariantMap{{"sid", sid}, {"source", sourceName(publication.source)},
                    {"kind", publication.kind == TrackKind::Video ? "video" : "audio"}, {"direction", "receive"},
                    {"status", status}, {"streams", streams}});
            }
            participantStatistics.insert(QString::fromStdString(remote.identity), tracks);
        }
        statistics.endSample();
        QVariantMap summary{{"sid", QString::fromStdString(room->Sid())},
            {"connectionQuality", qualityBars(local.connection_quality)}, {"participants", int(remotes.size()) + 1},
            {"publishedTracks", published}, {"subscribedTracks", subscribed}};
        if (uploadReady) summary.insert("uploadBps", upload);
        if (downloadReady) summary.insert("downloadBps", download);
        auto* session = owner;
        post([session, summary] {
            if (session->m_state != State::Connected) return;
            session->m_roomStatistics = summary;
            emit session->statisticsChanged();
        });
    }
    bool allowed(livekit::core::TrackSource source) const {
        if (!room) return false;
        const auto permissions = room->GetLocalParticipantSnapshot().permissions;
        return permissions.can_publish && (permissions.can_publish_sources.empty() ||
            std::find(permissions.can_publish_sources.begin(), permissions.can_publish_sources.end(), source)
                != permissions.can_publish_sources.end());
    }
    QString microphoneEnabled(bool enabled) {
        if (enabled == media.microphone) return {};
        if (enabled && !allowed(livekit::core::TrackSource::Microphone)) return tr("Publishing a microphone is not allowed by this token.");
        if (microphone) microphone->Stop();
        media.microphone = false;
        if (microphoneTrack && !room->GetLocalParticipant()->UnpublishTrack(microphoneTrack.get())) {
            return tr("Could not unpublish the microphone. Leave and rejoin before enabling it again.");
        }
        microphoneTrack.reset();
        microphone.reset();
        if (!enabled) return {};
        livekit::core::MicrophoneCaptureOptions options;
        options.device_id = media.inputDevice.toStdString();
        microphone = livekit::core::CreateMicrophoneAudioSourceUnique(options);
        if (!microphone) return tr("Could not open the microphone. Check the selected device and system permissions.");
        microphoneTrack = room->GetLocalParticipant()->CreateLocalAudioTrackUnique("microphone", microphone.get());
        livekit::core::TrackPublishOptions publish;
        publish.source = livekit::core::TrackSource::Microphone;
        if (!microphoneTrack || !room->GetLocalParticipant()->PublishTrack(microphoneTrack.get(), publish)) {
            microphone->Stop();
            microphoneTrack.reset();
            microphone.reset();
            return tr("Could not publish the microphone.");
        }
        media.microphone = true;
        return {};
    }
    QString cameraEnabled(bool enabled) {
        if (enabled == media.camera) return {};
        if (enabled && !allowed(livekit::core::TrackSource::Camera)) return tr("Publishing a camera is not allowed by this token.");
        if (camera) camera->Stop();
        media.camera = false;
        owner->m_videoFrames.remove("local-camera");
        if (cameraTrack && !room->GetLocalParticipant()->UnpublishTrack(cameraTrack.get())) {
            return tr("Could not unpublish the camera. Leave and rejoin before enabling it again.");
        }
        camera.reset();
        cameraTrack.reset();
        cameraSource.reset();
        if (!enabled) return {};
        cameraSource = livekit::core::CreateVideoSourceUnique();
        if (!cameraSource) return tr("Could not create the camera video source.");
        auto* source = cameraSource.get();
        auto* frames = &owner->m_videoFrames;
        media_capture::CameraCaptureConfig config;
        config.device_id = media.cameraDevice.toStdString();
#ifdef Q_OS_ANDROID
        if (config.device_id.empty()) config.device_id = AndroidCamera::preferredDevice();
#endif
#if defined(Q_OS_ANDROID) || defined(Q_OS_IOS)
        config.width = 640;
        config.height = 480;
        config.frames_per_second = 15;
#else
        config.width = media.setting.width;
        config.height = media.setting.height;
        config.frames_per_second = media.setting.fps;
#endif
        camera = media_capture::CreateCameraCapture(config, [source, frames](const media_capture::CameraFrameView& view) {
            const size_t size = size_t(view.row_stride_bytes) * view.height;
#ifdef Q_OS_ANDROID
            const auto rotation = AndroidCamera::rotation(view);
#else
            const auto rotation = view.rotation_degrees;
#endif
            auto pixels = convertBgra({view.data, size}, view.width, view.height, view.row_stride_bytes, rotation);
            if (pixels.rgba.isEmpty()) return;
            livekit::core::VideoFrame frame;
            frame.width = pixels.width; frame.height = pixels.height;
            frame.timestamp_us = view.timestamp_us;
            frame.rotation = static_cast<livekit::core::VideoRotation>(pixels.rotation);
            frame.format = livekit::core::VideoBufferType::RGBA;
            const auto* bytes = reinterpret_cast<const unsigned char*>(pixels.rgba.constData());
            frame.data.assign(bytes, bytes + pixels.rgba.size());
            source->CaptureFrame(frame);
            frames->put("local-camera", std::move(pixels));
        });
        if (!camera || !camera->Start()) {
            camera.reset(); cameraSource.reset();
            return tr("Could not open the camera. Check the selected device and system permissions.");
        }
        QElapsedTimer firstFrame;
        firstFrame.start();
        while (!source->Width() && firstFrame.elapsed() < 3000) QThread::msleep(10);
        if (!source->Width()) {
            camera->Stop(); camera.reset(); cameraSource.reset();
            owner->m_videoFrames.remove("local-camera");
            return tr("The camera opened but did not deliver a video frame.");
        }
        cameraTrack = room->GetLocalParticipant()->CreateLocalVideoTrackUnique("camera", source);
        livekit::core::TrackPublishOptions publish;
        publish.source = livekit::core::TrackSource::Camera;
        publish.video_encoding.max_framerate = float(config.frames_per_second);
        publish.simulcast = false;
        if (!cameraTrack || !room->GetLocalParticipant()->PublishTrack(cameraTrack.get(), publish)) {
            camera->Stop(); camera.reset(); cameraTrack.reset(); cameraSource.reset();
            owner->m_videoFrames.remove("local-camera");
            return tr("Could not publish the camera.");
        }
#ifdef Q_OS_ANDROID
        media.cameraDevice = QString::fromStdString(camera->DeviceId());
        enumerateDevices();
#endif
        media.camera = true;
        return {};
    }
    QString screenEnabled(bool enabled, const QString& sourceId) {
        if (!enabled && !screen && !screenTrack) return {};
        if (enabled && !allowed(livekit::core::TrackSource::ScreenShare)) return tr("Screen sharing is not allowed by this token.");
        if (screen) screen->Stop();
        media.screenSharing = false;
        media.screenPending = false;
        screenSourceId.clear();
        screenProbe.invalidate();
        owner->m_videoFrames.remove("local-screen");
        if (screenTrack && !room->GetLocalParticipant()->UnpublishTrack(screenTrack.get())) {
            return tr("Could not unpublish the shared screen. Leave and rejoin before sharing again.");
        }
        screen.reset(); screenTrack.reset(); screenSource.reset();
        if (!enabled) return {};
        const auto sources = screenSourcesWithTitles();
        const auto found = std::find_if(sources.begin(), sources.end(), [&](const auto& source) {
            return QString::fromStdString(source.id) == sourceId;
        });
        if (found == sources.end()) return tr("The selected screen or window is no longer available. Refresh the source list.");
        if (found->width > 4096 || found->height > 4096) return tr("The selected source exceeds the supported 4096-pixel dimensions.");
        screenSource = livekit::core::CreateVideoSourceUnique({true});
        if (!screenSource) return tr("Could not create the screen video source.");
        auto* source = screenSource.get();
        auto* frames = &owner->m_videoFrames;
        media_capture::ScreenCaptureConfig config;
        config.source_id = sourceId.toStdString(); config.frames_per_second = 10;
        screen = media_capture::CreateScreenCapture(config, [source, frames](const media_capture::ScreenFrameView& view) {
            const auto size = size_t(view.row_stride_bytes) * view.height;
            auto pixels = convertBgra({view.data, size}, view.width, view.height, view.row_stride_bytes);
            if (pixels.rgba.isEmpty()) return;
            livekit::core::VideoFrame frame;
            frame.width = pixels.width; frame.height = pixels.height;
            frame.timestamp_us = view.timestamp_us;
            frame.format = livekit::core::VideoBufferType::RGBA;
            const auto* bytes = reinterpret_cast<const unsigned char*>(pixels.rgba.constData());
            frame.data.assign(bytes, bytes + pixels.rgba.size());
            source->CaptureFrame(frame);
            frames->put("local-screen", std::move(pixels));
        });
        if (!screen || !screen->Start()) {
            screen.reset(); screenSource.reset();
            owner->m_videoFrames.remove("local-screen");
            return tr("Could not capture the selected screen or window. Check system permissions.");
        }
        if (sourceId == "portal:desktop") {
            // The compositor may wait indefinitely for user consent. Keep the room worker free.
            media.screenPending = true;
            screenSourceId = sourceId;
            screenProbe.start();
            return {};
        }
        QElapsedTimer firstFrame; firstFrame.start();
        while (!source->Width() && firstFrame.elapsed() < 3000) QThread::msleep(10);
        if (!source->Width()) {
            screen->Stop(); screen.reset(); screenSource.reset();
            owner->m_videoFrames.remove("local-screen");
            return tr("The selected source did not deliver a screen frame. Check that the window is visible.");
        }
        return publishScreen(sourceId);
    }
    QString publishScreen(const QString& sourceId) {
        media.screenPending = false;
        screenTrack = room->GetLocalParticipant()->CreateLocalVideoTrackUnique("screen", screenSource.get());
        livekit::core::TrackPublishOptions options;
        options.source = livekit::core::TrackSource::ScreenShare;
        options.simulcast = false;
        options.video_encoding = {2'500'000, 10};
        if (!screenTrack || !room->GetLocalParticipant()->PublishTrack(screenTrack.get(), options)) {
            screen->Stop(); screen.reset(); screenTrack.reset(); screenSource.reset();
            owner->m_videoFrames.remove("local-screen");
            return tr("Could not publish the selected screen or window.");
        }
        media.screenSharing = true;
        screenSourceId = sourceId;
        screenProbe.start();
        return {};
    }
    QString changeCamera(const QString& id, const CameraModes& modes, CameraSetting setting) {
        if (id == media.cameraDevice && setting == media.setting && modes == media.cameraModes) return {};
        const auto before = media;
        if (before.camera) {
            const auto error = cameraEnabled(false);
            if (!error.isEmpty()) return error;
        }
        media.cameraDevice = id;
        media.cameraModes = modes;
        media.setting = setting;
        if (!before.camera) return {};
        const auto error = cameraEnabled(true);
        if (error.isEmpty()) return {};
        media.cameraDevice = before.cameraDevice;
        media.cameraModes = before.cameraModes;
        media.setting = before.setting;
        const auto restore = cameraEnabled(true);
        return restore.isEmpty() ? error : tr("Could not restore the previous camera. %1").arg(restore);
    }
    QString chooseDevice(const QString& kind, const QString& id) {
        using Kind = livekit::core::MediaDeviceKind;
        const auto type = kind == "input" ? Kind::AudioInput : kind == "output" ? Kind::AudioOutput : Kind::VideoInput;
        auto devices = livekit::core::EnumerateMediaDevices();
        auto selected = std::find_if(devices.begin(), devices.end(), [&](const auto& device) {
            return device.kind == type && (id.isEmpty() ? device.is_default : QString::fromStdString(device.id) == id);
        });
        if (selected == devices.end() && id.isEmpty()) selected = std::find_if(devices.begin(), devices.end(),
            [&](const auto& device) { return device.kind == type; });
        if (selected == devices.end()) return tr("The selected device is no longer available. Refresh the device list.");
        const auto& actualId = selected->id;
        if (kind == "input") {
            if (microphone && media.microphone && !microphone->SwitchDevice(actualId)) return tr("Could not switch microphone.");
            media.inputDevice = id;
        } else if (kind == "output") {
            if (!room->SetAudioOutputDevice(actualId)) return tr("Could not switch speaker.");
            media.outputDevice = id;
            outputRoute = QString::fromStdString(actualId);
        } else if (kind == "camera") {
#if defined(Q_OS_ANDROID) || defined(Q_OS_IOS)
            if (camera && media.camera && !camera->SwitchDevice(actualId)) return tr("Could not switch camera.");
            media.cameraDevice = id;
#else
            if (camera && camera->DeviceId() == actualId) {
                media.cameraDevice = id;
                return {};
            }
            const auto modes = modesFor(QString::fromStdString(actualId));
            return changeCamera(id, modes, modes.preferred(media.setting));
#endif
        } else return tr("Unknown device type.");
        return {};
    }
#endif

#ifdef MEET_WITH_LIVEKIT
    struct Listener final : livekit::core::RoomEventInterface {
        Listener(LiveKitSession* session, quint64 generation) : session(session), generation(generation) {}
        void OnConnected() override {}
        void deliver(MeetingChatMessage message) {
            auto* target = session;
            const auto epoch = generation;
            QMetaObject::invokeMethod(target, [target, epoch, message = std::move(message)]() mutable {
                if (target->m_generation != epoch) return;
                message.isLocal = message.senderIdentity == target->m_localIdentity;
                emit target->chatMessageReceived(message);
            }, Qt::QueuedConnection);
        }
        void OnChatMessageReceived(const livekit::core::ChatMessage& message) override {
            if (auto owned = copyChat(message)) deliver(std::move(*owned));
        }
        void OnTextReceived(const livekit::core::TextReceivedEvent& event) override {
            if (event.topic != "lk.chat" || event.text.size() > ChatModel::MaxMessageBytes ||
                event.stream_id.size() > 240 || event.participant_identity.size() > 512) return;
            deliver({"text:" + QString::fromStdString(event.stream_id),
                     QString::fromStdString(event.participant_identity), {}, QString::fromStdString(event.text),
                     event.timestamp});
        }
        void OnConnectionStateChanged(livekit::core::RoomState state) override {
            // SDK threads only enqueue a notification; no borrowed SDK objects escape.
            if (state != livekit::core::RoomState::Reconnecting) return;
            auto* target = session;
            const auto epoch = generation;
            QMetaObject::invokeMethod(target, [target, epoch] {
                if (target->m_generation == epoch) target->setState(State::Reconnecting);
            }, Qt::QueuedConnection);
        }
        LiveKitSession* session;
        const quint64 generation;
    };
    std::unique_ptr<livekit::core::MicrophoneAudioSourceInterface> microphone;
    std::unique_ptr<livekit::core::VideoSourceInterface> screenSource;
    std::unique_ptr<media_capture::ScreenCapture> screen;
    std::unique_ptr<livekit::core::LocalTrackInterface> screenTrack;
    std::unique_ptr<livekit::core::LocalTrackInterface> microphoneTrack;
    std::unique_ptr<livekit::core::VideoSourceInterface> cameraSource;
    std::unique_ptr<media_capture::CameraCapture> camera;
    std::unique_ptr<livekit::core::LocalTrackInterface> cameraTrack;
    std::map<QString, std::shared_ptr<livekit::core::VideoStream>> streams;
    bool initialized = false;
    bool connectedOnce = false;
    QElapsedTimer elapsed;
    std::unique_ptr<Listener> listener;
    std::unique_ptr<livekit::core::RoomInterface> room;
#endif
    LiveKitSession* owner;
    QTimer* timer;
    QTimer* videoTimer;
    QString screenSourceId;
    QElapsedTimer screenProbe;
    QElapsedTimer deviceProbe;
    QString outputRoute;
    QVariantList deviceSnapshot;
#ifdef LKC_HAS_MEDIA_DEVICE_MONITOR
    livekit::core::MediaDeviceMonitor deviceMonitor;
#endif
    QElapsedTimer statisticsClock;
    RtcStatistics statistics;
    QHash<QString, QVariantList> participantStatistics;
    MeetingMediaState media;
    quint64 epoch = 0;
};

LiveKitSession::LiveKitSession(QObject* parent) : QObject(parent), m_backend(new Backend(this)) {
    m_backend->moveToThread(&m_thread);
    connect(&m_thread, &QThread::finished, m_backend, &QObject::deleteLater);
    m_thread.start();
}
LiveKitSession::~LiveKitSession() {
    ++m_generation;
    QMetaObject::invokeMethod(m_backend, [this] { m_backend->shutdown(); }, Qt::BlockingQueuedConnection);
    m_thread.quit();
    m_thread.wait();
}
QString LiveKitSession::sdkVersion() const {
#ifdef MEET_WITH_LIVEKIT
    return QString::fromStdString(livekit::core::Version());
#else
    return {};
#endif
}
bool LiveKitSession::available() const {
#ifdef MEET_WITH_LIVEKIT
    return true;
#else
    return false;
#endif
}
void LiveKitSession::setState(State state) {
    if (m_state == state) return;
    m_state = state;
    if (state != State::Connected) {
        m_roomStatistics.clear();
        emit statisticsChanged();
    }
    if (state == State::Disconnected || state == State::Failed) {
        m_media.microphone = false;
        m_media.camera = false;
        m_media.canPublishMicrophone = false;
        m_media.canPublishCamera = false;
        m_media.canSendChat = false;
        m_media.canPublishScreen = false;
        m_media.screenSharing = false;
        m_media.screenPending = false;
        m_screenSources.clear();
        emit screenSourcesChanged();
        m_localIdentity.clear();
        m_chatSending = false;
        emit chatSendingChanged();
        m_mediaBusy = false;
        m_videoFrames.clear();
        emit mediaChanged();
    }
    emit stateChanged(state);
}
void LiveKitSession::join(const QString& url, const QString& token) {
    if (m_state != State::Disconnected && m_state != State::Failed) return;
    if (!available()) {
        setState(State::Failed);
        emit errorOccurred(tr("This build has no LiveKit support. Build with MEET_WITH_LIVEKIT=ON."));
        return;
    }
    const auto generation = ++m_generation;
    setState(State::Connecting);
    QMetaObject::invokeMethod(m_backend, [this, generation, url, token] {
        if (m_generation.load() != generation) return;
        m_backend->start(generation, url, token);
    }, Qt::QueuedConnection);
}
void LiveKitSession::leave() {
    const auto generation = ++m_generation;
    if (m_state == State::Disconnected) return;
    // Failed attempts have already torn down their room before reporting failure.
    if (m_state == State::Failed) {
        setState(State::Disconnected);
        return;
    }
    m_mediaBusy = false;
    m_chatSending = false;
    emit chatSendingChanged();
    emit mediaChanged();
    m_videoFrames.clear();
    setState(State::Disconnecting);
    QMetaObject::invokeMethod(m_backend, [this, generation] {
        m_backend->cleanup();
        m_backend->epoch = generation;
        m_backend->report(State::Disconnected);
    }, Qt::QueuedConnection);
}

void LiveKitSession::runMedia(std::function<QString(Backend&)> action) {
    if (m_state != State::Connected || m_mediaBusy) return;
    m_mediaBusy = true;
    emit mediaChanged();
    const auto generation = m_generation.load();
    QMetaObject::invokeMethod(m_backend, [this, generation, action = std::move(action)] {
        if (m_generation.load() != generation) return;
        QString error;
        try {
#ifdef MEET_WITH_LIVEKIT
            if (!m_backend->room || !m_backend->room->IsConnected()) error = tr("The room is no longer connected.");
            else
#endif
                error = action(*m_backend);
        } catch (...) {
            m_backend->cleanup();
            error = tr("The media operation failed. Rejoin the meeting to try again.");
            m_backend->report(State::Failed, error);
        }
        m_backend->reportMedia();
        m_backend->post([this, error] {
            m_mediaBusy = false;
            emit mediaChanged();
            if (!error.isEmpty()) emit errorOccurred(error);
        });
    }, Qt::QueuedConnection);
}
void LiveKitSession::refreshDevices() {
    runMedia([](Backend& backend) { backend.enumerateDevices(); return QString{}; });
}
void LiveKitSession::setMicrophoneEnabled(bool enabled) {
    runMedia([enabled](Backend& backend) {
#ifdef MEET_WITH_LIVEKIT
        return backend.microphoneEnabled(enabled);
#else
        Q_UNUSED(backend); Q_UNUSED(enabled); return QString{};
#endif
    });
}
void LiveKitSession::setCameraEnabled(bool enabled) {
    runMedia([enabled](Backend& backend) {
#ifdef MEET_WITH_LIVEKIT
        return backend.cameraEnabled(enabled);
#else
        Q_UNUSED(backend); Q_UNUSED(enabled); return QString{};
#endif
    });
}
void LiveKitSession::setAudioPlaybackEnabled(bool enabled) {
    // Also configurable before joining, allowing media integration tests to
    // receive video while never opening a physical audio output.
    if (m_state == State::Disconnected || m_state == State::Failed) {
        m_media.playback = enabled;
        QMetaObject::invokeMethod(m_backend, [this, enabled] { m_backend->media.playback = enabled; }, Qt::QueuedConnection);
        emit mediaChanged();
        return;
    }
    runMedia([enabled](Backend& backend) {
        backend.media.playback = enabled;
#ifdef MEET_WITH_LIVEKIT
        if (backend.room) backend.room->SetSpeakerMuted(!enabled);
#endif
        backend.refresh();
        return QString{};
    });
}
void LiveKitSession::selectCameraMode(const QString& resolution, int fps) {
    runMedia([resolution, fps](Backend& backend) {
#ifdef MEET_WITH_LIVEKIT
        const auto& media = backend.media;
        for (auto setting : media.cameraModes.modes) {
            if (setting.resolution() != resolution || (fps && setting.fps != fps)) continue;
            if (!fps) {
                setting.fps = media.setting.fps;
                setting = media.cameraModes.preferred(setting);
            }
            return backend.changeCamera(media.cameraDevice, media.cameraModes, setting);
        }
#else
        Q_UNUSED(backend);
#endif
        return tr("This camera mode is unavailable.");
    });
}
void LiveKitSession::selectDevice(const QString& kind, const QString& id) {
    runMedia([kind, id](Backend& backend) {
#ifdef MEET_WITH_LIVEKIT
        return backend.chooseDevice(kind, id);
#else
        Q_UNUSED(backend); Q_UNUSED(kind); Q_UNUSED(id); return QString{};
#endif
    });
}

bool LiveKitSession::sendChatMessage(const QString& text) {
    if (m_chatSending) return false;
    if (m_state != State::Connected || !m_media.canSendChat) {
        emit errorOccurred(tr("Chat is unavailable in the current room or for this token."));
        return false;
    }
    if (text.trimmed().isEmpty()) {
        emit errorOccurred(tr("Enter a message."));
        return false;
    }
    if (text.toUtf8().size() > ChatModel::MaxMessageBytes) {
        emit errorOccurred(tr("Messages must be no larger than 8 KiB of UTF-8 text."));
        return false;
    }
    m_chatSending = true;
    emit chatSendingChanged();
    const auto generation = m_generation.load();
    QMetaObject::invokeMethod(m_backend, [this, generation, text] {
        if (m_generation != generation) return;
        std::optional<MeetingChatMessage> sent;
#ifdef MEET_WITH_LIVEKIT
        try {
            if (m_backend->room && m_backend->room->IsConnected() &&
                m_backend->room->GetLocalParticipantSnapshot().permissions.can_publish_data) {
                auto* participant = m_backend->room->GetLocalParticipant();
                livekit::core::StreamTextOptions options;
                options.topic = "lk.chat";
                options.total_size = text.toUtf8().size();
                if (auto writer = participant->StreamText(options)) {
                    const auto info = writer->Info();
                    if (writer->Write(text.toStdString()) && writer->Close()) {
                        sent = MeetingChatMessage{"text:" + QString::fromStdString(info.stream_id),
                            QString::fromStdString(participant->Identity()), {}, text, info.timestamp, 0, false, true};
                    } else if (!writer->IsClosed()) writer->Cancel("send failed");
                }
            }
        } catch (...) { /* SDK errors may contain request details; report a generic error below. */ }
#endif
        m_backend->post([this, sent] {
            m_chatSending = false;
            emit chatSendingChanged();
            if (!sent) {
                emit errorOccurred(tr("Could not send the message. Your draft has been kept; try again."));
                return;
            }
            emit chatMessageReceived(*sent);
            emit chatMessageSent();
        });
    }, Qt::QueuedConnection);
    return true;
}

void LiveKitSession::refreshScreenSources() {
    runMedia([](Backend& backend) {
        QVariantList sources;
#ifdef MEET_WITH_LIVEKIT
        for (const auto& source : screenSourcesWithTitles()) {
            const bool isScreen = source.kind == media_capture::ScreenSourceKind::Monitor;
            const auto kind = isScreen ? tr("Display") : tr("Window");
            const auto name = QString::fromStdString(source.label);
            sources.append(QVariantMap{{"id", QString::fromStdString(source.id)},
                {"kind", isScreen ? "screen" : "window"}, {"name", name},
                {"label", kind + " - " + name}});
        }
#endif
        auto* session = backend.owner;
        backend.post([session, sources] {
            session->m_screenSources = sources;
            emit session->screenSourcesChanged();
        });
        return QString{};
    });
}
void LiveKitSession::startScreenShare(const QString& sourceId) {
    runMedia([sourceId](Backend& backend) {
#ifdef MEET_WITH_LIVEKIT
        return backend.screenEnabled(true, sourceId);
#else
        Q_UNUSED(backend); Q_UNUSED(sourceId); return QString{};
#endif
    });
}
void LiveKitSession::stopScreenShare() {
    runMedia([](Backend& backend) {
#ifdef MEET_WITH_LIVEKIT
        return backend.screenEnabled(false, {});
#else
        Q_UNUSED(backend); return QString{};
#endif
    });
}
