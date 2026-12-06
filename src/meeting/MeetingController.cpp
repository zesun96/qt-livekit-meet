#include "MeetingController.h"

#include <QUrl>

MeetingController::MeetingController(QObject* parent)
    : QObject(parent), m_session(this), m_participants(this) {
    connect(&m_session, &LiveKitSession::errorOccurred, this, &MeetingController::setError);
}

void MeetingController::preview(const QString& roomName, const QString& displayName) {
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
    clearError();
    const QUrl endpoint(url.trimmed());
    const auto scheme = endpoint.scheme();
    if (!endpoint.isValid() || endpoint.host().isEmpty() ||
        (scheme != "http" && scheme != "https" && scheme != "ws" && scheme != "wss") ||
        !endpoint.userInfo().isEmpty()) {
        setError(tr("Enter a valid LiveKit server URL."));
        return;
    }
    if (token.trimmed().isEmpty()) {
        setError(tr("Enter a participant token."));
        return;
    }
    m_session.join(url.trimmed(), token.trimmed());
}

void MeetingController::leave() {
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
