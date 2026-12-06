#include "LiveKitSession.h"
#include <QElapsedTimer>
#include <QTimer>
#include <functional>
#include <memory>
#include <map>
#include <set>
#include <algorithm>
#ifdef MEET_WITH_LIVEKIT
#include <livekit/core/livekit_client.h>
#include <media_capture/camera_capture.h>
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
        room.reset();
#endif
        media.microphone = false;
        media.camera = false;
        media.canPublishMicrophone = false;
        media.canPublishCamera = false;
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
        owner->m_playedAudioFrames.store(room->GetAudioPlaybackStats().played_frames);
        report(state == SdkState::Connected ? State::Connected : State::Reconnecting);
        QList<MeetingParticipant> participants;
        const auto local = room->GetLocalParticipantSnapshot();
        media.canPublishMicrophone = allowed(livekit::core::TrackSource::Microphone);
        media.canPublishCamera = allowed(livekit::core::TrackSource::Camera);
        participants.append({QString::fromStdString(local.identity), QString::fromStdString(local.name),
                             true, local.speaking, media.microphone, media.camera,
                             media.camera ? QStringLiteral("local-camera") : QString{}});
        std::set<QString> liveVideo;
        for (const auto& remote : room->GetRemoteParticipantSnapshots()) {
            MeetingParticipant entry{QString::fromStdString(remote.identity),
                                     QString::fromStdString(remote.name), false, remote.speaking};
            for (const auto& publication : remote.publications) {
                using namespace livekit::core;
                const bool wantVideo = publication.kind == TrackKind::Video && publication.source == TrackSource::Camera;
                const bool wantAudio = publication.kind == TrackKind::Audio && media.playback;
                const bool want = (wantVideo || wantAudio) && publication.subscription_allowed;
                const bool requested = publication.subscription_status != TrackSubscriptionStatus::Unsubscribed;
                if (want != requested && state == SdkState::Connected) {
                    room->SetRemoteTrackSubscribed(remote.sid, publication.sid, want);
                }
                if (publication.source == TrackSource::Microphone && !publication.muted) entry.microphoneEnabled = true;
                if (!wantVideo || publication.muted) continue;
                entry.cameraEnabled = true;
                if (!publication.subscribed_track) continue;
                entry.videoTrack = QString::fromStdString(publication.sid);
                liveVideo.insert(entry.videoTrack);
                auto existing = streams.find(entry.videoTrack);
                if (existing != streams.end() && existing->second->IsClosed()) {
                    streams.erase(existing);
                    owner->m_videoFrames.remove(entry.videoTrack);
                }
                if (!streams.contains(entry.videoTrack)) {
                    if (auto stream = room->CreateVideoStream(remote.identity, publication.sid, {1})) {
                        streams.emplace(entry.videoTrack, std::move(stream));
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
        post([session, name, participants] { emit session->participantsChanged(name, participants); });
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
    void enumerateDevices() {
        QVariantList inputs{{QVariantMap{{"id", ""}, {"label", tr("System default")}}}};
        QVariantList outputs = inputs, cameras = inputs;
#ifdef MEET_WITH_LIVEKIT
        for (const auto& device : livekit::core::EnumerateMediaDevices()) {
            QVariantMap item{{"id", QString::fromStdString(device.id)},
                             {"label", QString::fromStdString(device.label)}};
            using Kind = livekit::core::MediaDeviceKind;
            if (device.kind == Kind::AudioInput) inputs.append(item);
            else if (device.kind == Kind::AudioOutput) outputs.append(item);
            else cameras.append(item);
        }
#endif
        auto* session = owner;
        post([session, inputs, outputs, cameras] {
            session->m_audioInputs = inputs;
            session->m_audioOutputs = outputs;
            session->m_cameras = cameras;
            emit session->devicesChanged();
        });
    }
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
        config.width = 640; config.height = 360; config.frames_per_second = 15;
        camera = media_capture::CreateCameraCapture(config, [source, frames](const media_capture::CameraFrameView& view) {
            const size_t size = size_t(view.row_stride_bytes) * view.height;
            auto pixels = convertBgra({view.data, size}, view.width, view.height, view.row_stride_bytes, view.rotation_degrees);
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
        publish.simulcast = false;
        if (!cameraTrack || !room->GetLocalParticipant()->PublishTrack(cameraTrack.get(), publish)) {
            camera->Stop(); camera.reset(); cameraTrack.reset(); cameraSource.reset();
            owner->m_videoFrames.remove("local-camera");
            return tr("Could not publish the camera.");
        }
        media.camera = true;
        return {};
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
        } else if (kind == "camera") {
            if (camera && media.camera && !camera->SwitchDevice(actualId)) return tr("Could not switch camera.");
            media.cameraDevice = id;
        } else return tr("Unknown device type.");
        return {};
    }
#endif

#ifdef MEET_WITH_LIVEKIT
    struct Listener final : livekit::core::RoomEventInterface {
        Listener(LiveKitSession* session, quint64 generation) : session(session), generation(generation) {}
        void OnConnected() override {}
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
    if (state == State::Disconnected || state == State::Failed) {
        m_media.microphone = false;
        m_media.camera = false;
        m_media.canPublishMicrophone = false;
        m_media.canPublishCamera = false;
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
void LiveKitSession::selectDevice(const QString& kind, const QString& id) {
    runMedia([kind, id](Backend& backend) {
#ifdef MEET_WITH_LIVEKIT
        return backend.chooseDevice(kind, id);
#else
        Q_UNUSED(backend); Q_UNUSED(kind); Q_UNUSED(id); return QString{};
#endif
    });
}
