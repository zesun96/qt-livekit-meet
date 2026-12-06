#pragma once
#include <QAbstractListModel>
#include <QList>
#include <QString>
#include <QVariantList>

struct MeetingParticipant {
    QString identity;
    QString displayName;
    bool isLocal = false;
    bool speaking = false;
    bool microphoneEnabled = false;
    bool cameraEnabled = false;
    QString videoTrack;
    bool screenSharing = false;
    QString screenTrack;
    QString sid;
    int connectionQuality = -1;
    QVariantList rtcTracks;
    bool operator==(const MeetingParticipant&) const = default;
};

class ParticipantModel final : public QAbstractListModel {
    Q_OBJECT
public:
    enum Role { IdentityRole = Qt::UserRole + 1, DisplayNameRole, IsLocalRole, SpeakingRole,
                MicrophoneEnabledRole, CameraEnabledRole, VideoTrackRole, ScreenSharingRole, ScreenTrackRole,
                SidRole, ConnectionQualityRole, RtcTracksRole };
    explicit ParticipantModel(QObject* parent = nullptr);
    int rowCount(const QModelIndex& parent = {}) const override;
    QVariant data(const QModelIndex& index, int role) const override;
    QHash<int, QByteArray> roleNames() const override;
    void setLocalParticipant(const QString& displayName);
    void synchronize(const QList<MeetingParticipant>& participants);
    void clear();
private:
    QList<MeetingParticipant> m_participants;
};
