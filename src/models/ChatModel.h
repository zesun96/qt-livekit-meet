#pragma once

#include <QAbstractListModel>
#include <QList>
#include <QString>

struct MeetingChatMessage {
    QString id;
    QString senderIdentity;
    QString senderName;
    QString body;
    qint64 timestamp = 0;
    qint64 editTimestamp = 0;
    bool deleted = false;
    bool isLocal = false;
};

class ChatModel final : public QAbstractListModel {
    Q_OBJECT
    Q_PROPERTY(int count READ count NOTIFY countChanged)
public:
    static constexpr int MaxMessages = 500;
    static constexpr int MaxMessageBytes = 8192;
    enum Role { MessageIdRole = Qt::UserRole + 1, SenderIdentityRole, SenderNameRole,
                BodyRole, SentAtRole, IsLocalRole, DeletedRole, EditedRole };
    enum class Change { Ignored, Added, Updated };
    explicit ChatModel(QObject* parent = nullptr) : QAbstractListModel(parent) {}
    int count() const { return m_messages.size(); }
    int rowCount(const QModelIndex& parent = {}) const override;
    QVariant data(const QModelIndex& index, int role) const override;
    QHash<int, QByteArray> roleNames() const override;
    Change upsert(MeetingChatMessage message);
    void clear();
signals:
    void countChanged();
private:
    QList<MeetingChatMessage> m_messages;
};
