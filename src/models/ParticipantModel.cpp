#include "ParticipantModel.h"
#include <QSet>

ParticipantModel::ParticipantModel(QObject* parent) : QAbstractListModel(parent) {}
int ParticipantModel::rowCount(const QModelIndex& parent) const {
    return parent.isValid() ? 0 : m_participants.size();
}
QVariant ParticipantModel::data(const QModelIndex& index, int role) const {
    if (!index.isValid() || index.model() != this || index.column() != 0 ||
        index.row() < 0 || index.row() >= m_participants.size()) return {};
    const auto& participant = m_participants[index.row()];
    switch (role) {
    case IdentityRole: return participant.identity;
    case DisplayNameRole: return participant.displayName;
    case IsLocalRole: return participant.isLocal;
    case SpeakingRole: return participant.speaking;
    case MicrophoneEnabledRole: return participant.microphoneEnabled;
    case CameraEnabledRole: return participant.cameraEnabled;
    case VideoTrackRole: return participant.videoTrack;
    case ScreenSharingRole: return participant.screenSharing;
    case ScreenTrackRole: return participant.screenTrack;
    case SidRole: return participant.sid;
    case ConnectionQualityRole: return participant.connectionQuality;
    case RtcTracksRole: return participant.rtcTracks;
    default: return {};
    }
}
QHash<int, QByteArray> ParticipantModel::roleNames() const {
    return {{IdentityRole, "identity"}, {DisplayNameRole, "displayName"},
            {IsLocalRole, "isLocal"}, {SpeakingRole, "speaking"},
            {MicrophoneEnabledRole, "microphoneEnabled"}, {CameraEnabledRole, "cameraEnabled"},
            {VideoTrackRole, "videoTrackId"}, {ScreenSharingRole, "screenSharing"}, {ScreenTrackRole, "screenTrackId"},
            {SidRole, "participantSid"}, {ConnectionQualityRole, "connectionQuality"}, {RtcTracksRole, "rtcTracks"}};
}
void ParticipantModel::setLocalParticipant(const QString& displayName) {
    synchronize(displayName.isEmpty() ? QList<MeetingParticipant>{}
                                    : QList<MeetingParticipant>{{"local-preview", displayName, true}});
}
void ParticipantModel::synchronize(const QList<MeetingParticipant>& participants) {
    const auto previous = m_speaker >= 0 ? m_participants[m_speaker].identity : QString{};
    QList<MeetingParticipant> normalized;
    QSet<QString> identities;
    for (auto participant : participants) {
        if (participant.identity.isEmpty() || identities.contains(participant.identity)) continue;
        identities.insert(participant.identity);
        if (participant.displayName.isEmpty()) participant.displayName = participant.identity;
        normalized.append(participant);
    }
    for (int row = m_participants.size() - 1; row >= 0; --row) {
        if (!identities.contains(m_participants[row].identity)) {
            beginRemoveRows({}, row, row);
            m_participants.removeAt(row);
            endRemoveRows();
        }
    }
    // Keep row order stable so speaking/name updates retain QML delegates.
    for (const auto& participant : normalized) {
        int row = 0;
        while (row < m_participants.size() && m_participants[row].identity != participant.identity) ++row;
        if (row == m_participants.size()) {
            beginInsertRows({}, row, row);
            m_participants.append(participant);
            endInsertRows();
        } else if (m_participants[row] != participant) {
            m_participants[row] = participant;
            emit dataChanged(index(row), index(row));
        }
    }
    // Keep the current speaker through silence and overlapping speech.
    int selected = -1, best = -1;
    for (int i = 0; i < m_participants.size(); ++i) {
        const auto& person = m_participants[i];
        const int score = (person.speaking ? 8 : 0) + (person.identity == previous ? 4 : 0)
            + (person.isLocal ? 0 : 2) + (person.cameraEnabled ? 1 : 0);
        if (score > best) {
            best = score;
            selected = i;
        }
    }
    if (m_speaker != selected) {
        m_speaker = selected;
        emit speakerChanged();
    }
}
void ParticipantModel::clear() { synchronize({}); }
