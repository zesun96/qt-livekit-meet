#include "MeetingController.h"

#include <QUrl>

MeetingController::MeetingController(QObject* parent)
    : QObject(parent), m_session(this), m_participants(this) {
    connect(&m_session, &LiveKitSession::errorOccurred, this, &MeetingController::setError);
    connect(&m_session, &LiveKitSession::mediaChanged, this, &MeetingController::mediaChanged);
    connect(&m_session, &LiveKitSession::devicesChanged, this, &MeetingController::devicesChanged);
    connect(&m_session, &LiveKitSession::stateChanged, this, [this](LiveKitSession::State state) {
        if (state == LiveKitSession::State::Failed || state == LiveKitSession::State::Disconnected) {
            m_participants.clear();
            m_roomName.clear();
        }
        emit stateChanged();
    });
    connect(&m_session, &LiveKitSession::participantsChanged, this,
            [this](const QString& roomName, const QList<MeetingParticipant>& participants) {
        m_participants.synchronize(participants);
        if (m_roomName != roomName) {
            m_roomName = roomName;
            emit stateChanged();
        }
    });
}

bool MeetingController::meetingVisible() const {
    const auto state = m_session.state();
    return m_inPreview || (state != LiveKitSession::State::Disconnected &&
                           state != LiveKitSession::State::Failed);
}

QString MeetingController::connectionState() const {
    if (m_inPreview) return "preview";
    switch (m_session.state()) {
    case LiveKitSession::State::Connecting: return "connecting";
    case LiveKitSession::State::Connected: return "connected";
    case LiveKitSession::State::Reconnecting: return "reconnecting";
    case LiveKitSession::State::Disconnecting: return "disconnecting";
    case LiveKitSession::State::Failed: return "failed";
    default: return "disconnected";
    }
}

QString MeetingController::statusText() const {
    if (m_inPreview) return tr("UI preview");
    switch (m_session.state()) {
    case LiveKitSession::State::Connecting: return tr("Connecting...");
    case LiveKitSession::State::Connected: return tr("Connected");
    case LiveKitSession::State::Reconnecting: return tr("Reconnecting...");
    case LiveKitSession::State::Disconnecting: return tr("Leaving...");
    case LiveKitSession::State::Failed: return tr("Connection failed");
    default: return tr("Disconnected");
    }
}

void MeetingController::preview(const QString& roomName, const QString& displayName) {
    if (meetingVisible() && !m_inPreview) return;
    if (m_session.state() == LiveKitSession::State::Failed) m_session.leave();
    clearError();
    if (displayName.trimmed().isEmpty()) {
        setError(tr("Enter your name."));
        return;
    }
    m_roomName = roomName.trimmed().isEmpty() ? tr("My meeting") : roomName.trimmed();
    m_participants.setLocalParticipant(displayName.trimmed());
    m_inPreview = true;
    emit stateChanged();
}

void MeetingController::join(const QString& url, const QString& token) {
    if (meetingVisible()) return;
    clearError();
    const QUrl endpoint(url.trimmed());
    const auto scheme = endpoint.scheme();
    if (!endpoint.isValid() || endpoint.host().isEmpty() ||
        (scheme != "http" && scheme != "https" && scheme != "ws" && scheme != "wss") ||
        !endpoint.userInfo().isEmpty() || endpoint.hasQuery() || endpoint.hasFragment()) {
        setError(tr("Enter a valid LiveKit server URL."));
        return;
    }
    if (token.trimmed().isEmpty()) {
        setError(tr("Enter a participant token."));
        return;
    }
    QUrl rtcEndpoint = endpoint;
    if (scheme == "ws") rtcEndpoint.setScheme("http");
    if (scheme == "wss") rtcEndpoint.setScheme("https");
    auto path = rtcEndpoint.path();
    while (path.endsWith('/')) path.chop(1);
    if (!path.endsWith("/rtc")) path += "/rtc";
    rtcEndpoint.setPath(path);
    m_session.join(rtcEndpoint.toString(), token.trimmed());
}

void MeetingController::leave() {
    m_session.leave();
    m_inPreview = false;
    m_roomName.clear();
    m_participants.clear();
    clearError();
    emit stateChanged();
}

void MeetingController::clearError() {
    setError({});
}

void MeetingController::setError(const QString& message) {
    if (m_errorMessage == message) return;
    m_errorMessage = message;
    emit errorChanged();
}
