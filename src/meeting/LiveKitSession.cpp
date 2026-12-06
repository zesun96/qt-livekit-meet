#include "LiveKitSession.h"
#include <QElapsedTimer>
#include <QTimer>
#include <functional>
#include <memory>
#ifdef MEET_WITH_LIVEKIT
#include <livekit/core/livekit_client.h>
#endif

// Room operations and teardown run on one worker. SDK pointers never cross
// into QML; immutable snapshots are posted to the owning Qt thread by value.
struct LiveKitSession::Backend final : QObject {
    explicit Backend(LiveKitSession* session) : owner(session), timer(new QTimer(this)) {
        timer->setInterval(100);
        connect(timer, &QTimer::timeout, this, [this] { refresh(); });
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
#ifdef MEET_WITH_LIVEKIT
        if (room) {
            room->RemoveEventListener();
            room->Disconnect();
            room.reset();
        }
        listener.reset();
#endif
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
            // Media subscription is added in the later media milestone.
            options.auto_subscribe = false;
            options.join_retries = 0;
            connectedOnce = false;
            elapsed.start();
            if (!room->Connect(url.toStdString(), token.toStdString(), options)) {
                cleanup();
                report(State::Failed, tr("Could not join. Check the server URL and participant token."));
                return;
            }
            timer->start();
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
        report(state == SdkState::Connected ? State::Connected : State::Reconnecting);
        QList<MeetingParticipant> participants;
        const auto local = room->GetLocalParticipantSnapshot();
        participants.append({QString::fromStdString(local.identity), QString::fromStdString(local.name),
                             true, local.speaking});
        for (const auto& remote : room->GetRemoteParticipantSnapshots()) {
            participants.append({QString::fromStdString(remote.identity),
                                 QString::fromStdString(remote.name), false, remote.speaking});
        }
        const auto name = QString::fromStdString(room->Name());
        auto* session = owner;
        post([session, name, participants] { emit session->participantsChanged(name, participants); });
#endif
    }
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
    bool initialized = false;
    bool connectedOnce = false;
    QElapsedTimer elapsed;
    std::unique_ptr<Listener> listener;
    std::unique_ptr<livekit::core::RoomInterface> room;
#endif
    LiveKitSession* owner;
    QTimer* timer;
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
    setState(State::Disconnecting);
    QMetaObject::invokeMethod(m_backend, [this, generation] {
        m_backend->cleanup();
        m_backend->epoch = generation;
        m_backend->report(State::Disconnected);
    }, Qt::QueuedConnection);
}
