#include "MeetingController.h"

#include <QUrl>
#include <algorithm>

MeetingController::MeetingController(QObject* parent)
    : QObject(parent), m_session(this), m_participants(this), m_chat(this) {
    connect(&m_session, &LiveKitSession::errorOccurred, this, &MeetingController::setError);
    connect(&m_session, &LiveKitSession::statisticsChanged, this, &MeetingController::statisticsChanged);
    connect(&m_session, &LiveKitSession::mediaChanged, this, &MeetingController::mediaChanged);
    connect(&m_session, &LiveKitSession::devicesChanged, this, &MeetingController::devicesChanged);
    connect(&m_session, &LiveKitSession::screenSourcesChanged, this, &MeetingController::screenSourcesChanged);
    connect(&m_screenPreviews, &ScreenPreviews::changed, this, &MeetingController::screenPreviewsChanged);
    connect(&m_session, &LiveKitSession::chatSendingChanged, this, &MeetingController::chatStateChanged);
    connect(&m_session, &LiveKitSession::chatMessageSent, this, &MeetingController::chatMessageSent);
    connect(&m_session, &LiveKitSession::chatMessageReceived, this, [this](MeetingChatMessage message) {
        for (int row = 0; row < m_participants.rowCount(); ++row) {
            const auto index = m_participants.index(row);
            if (m_participants.data(index, ParticipantModel::IdentityRole).toString() == message.senderIdentity) {
                message.senderName = m_participants.data(index, ParticipantModel::DisplayNameRole).toString();
                break;
            }
        }
        if (m_chat.upsert(message) == ChatModel::Change::Added && !message.isLocal && !m_chatOpen) {
            m_unreadMessages = std::min(m_unreadMessages + 1, ChatModel::MaxMessages);
            emit chatStateChanged();
        }
    });
    connect(&m_session, &LiveKitSession::stateChanged, this, [this](LiveKitSession::State state) {
        if (state != LiveKitSession::State::Connected) clearScreenPreviews();
        if (state == LiveKitSession::State::Failed || state == LiveKitSession::State::Disconnected) {
            m_participants.clear();
            refreshPresentation();
            m_roomName.clear();
            m_chat.clear();
            m_unreadMessages = 0;
            setChatOpen(false);
            emit chatStateChanged();
        }
        emit stateChanged();
    });
    connect(&m_session, &LiveKitSession::participantsChanged, this,
            [this](const QString& roomName, const QList<MeetingParticipant>& participants) {
        m_participants.synchronize(participants);
        refreshPresentation();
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
    clearScreenPreviews();
    m_session.leave();
    m_inPreview = false;
    m_roomName.clear();
    m_participants.clear();
    refreshPresentation();
    m_chat.clear();
    m_unreadMessages = 0;
    setChatOpen(false);
    emit chatStateChanged();
    clearError();
    emit stateChanged();
}

void MeetingController::clearError() {
    setError({});
}

void MeetingController::requestScreenPreviews(const QStringList& sources) {
    if (connectionState() != "connected" || !canPublishScreen()) return;
    QStringList valid;
    const auto available = screenSources();
    for (const auto& id : sources) {
        if (id == "portal:desktop") continue;
        if (std::any_of(available.begin(), available.end(), [&](const auto& entry) {
            return entry.toMap().value("id").toString() == id;
        })) valid.append(id);
        if (valid.size() == ScreenPreviews::MaxSources) break;
    }
    m_screenPreviews.request(valid);
}

void MeetingController::setChatOpen(bool open) {
    if (m_chatOpen == open && (!open || !m_unreadMessages)) return;
    m_chatOpen = open;
    if (open) m_unreadMessages = 0;
    emit chatStateChanged();
}

void MeetingController::refreshPresentation() {
    QVariantList shares;
    bool activeExists = false;
    for (int row = 0; row < m_participants.rowCount(); ++row) {
        const auto index = m_participants.index(row);
        const auto track = m_participants.data(index, ParticipantModel::ScreenTrackRole).toString();
        if (track.isEmpty()) continue;
        shares.append(QVariantMap{{"track", track}, {"name", m_participants.data(index, ParticipantModel::DisplayNameRole)}});
        activeExists = activeExists || track == m_activeScreenTrack;
    }
    const auto active = activeExists ? m_activeScreenTrack : shares.isEmpty() ? QString{} : shares.first().toMap().value("track").toString();
    if (shares == m_screenShares && active == m_activeScreenTrack) return;
    m_screenShares = shares;
    m_activeScreenTrack = active;
    emit presentationChanged();
}

QString MeetingController::activePresenter() const {
    for (const auto& share : m_screenShares) {
        const auto value = share.toMap();
        if (value.value("track").toString() == m_activeScreenTrack) return value.value("name").toString();
    }
    return {};
}

void MeetingController::selectScreenShare(const QString& track) {
    refreshPresentation();
    for (const auto& share : m_screenShares) {
        if (share.toMap().value("track").toString() != track || m_activeScreenTrack == track) continue;
        m_activeScreenTrack = track;
        emit presentationChanged();
        return;
    }
}

void MeetingController::setError(const QString& message) {
    if (m_errorMessage == message) return;
    m_errorMessage = message;
    emit errorChanged();
}
