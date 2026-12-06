#pragma once

#include <QAbstractListModel>
#include <QString>

// Preview currently contains only the local participant. Remote participants
// will be introduced when SDK event subscriptions are implemented.
class ParticipantModel final : public QAbstractListModel {
    Q_OBJECT

public:
    enum Role { IdentityRole = Qt::UserRole + 1, DisplayNameRole, IsLocalRole };
    explicit ParticipantModel(QObject* parent = nullptr);
    int rowCount(const QModelIndex& parent = {}) const override;
    QVariant data(const QModelIndex& index, int role) const override;
    QHash<int, QByteArray> roleNames() const override;
    void setLocalParticipant(const QString& displayName);
    void clear();

private:
    QString m_displayName;
};
