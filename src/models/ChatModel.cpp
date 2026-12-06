#include "ChatModel.h"
#include <QDateTime>

int ChatModel::rowCount(const QModelIndex& parent) const {
    return parent.isValid() ? 0 : m_messages.size();
}
QVariant ChatModel::data(const QModelIndex& index, int role) const {
    if (!index.isValid() || index.model() != this || index.column() != 0 ||
        index.row() < 0 || index.row() >= m_messages.size()) return {};
    const auto& message = m_messages[index.row()];
    switch (role) {
    case MessageIdRole: return message.id;
    case SenderIdentityRole: return message.senderIdentity;
    case SenderNameRole: return message.senderName;
    case BodyRole: return message.deleted ? QString{} : message.body;
    case SentAtRole: return QDateTime::fromMSecsSinceEpoch(message.timestamp).toString("HH:mm");
    case IsLocalRole: return message.isLocal;
    case DeletedRole: return message.deleted;
    case EditedRole: return message.editTimestamp > 0;
    default: return {};
    }
}
QHash<int, QByteArray> ChatModel::roleNames() const {
    return {{MessageIdRole, "messageId"}, {SenderIdentityRole, "senderIdentity"},
            {SenderNameRole, "senderName"}, {BodyRole, "body"}, {SentAtRole, "sentAt"},
            {IsLocalRole, "isLocal"}, {DeletedRole, "deleted"}, {EditedRole, "edited"}};
}
ChatModel::Change ChatModel::upsert(MeetingChatMessage message) {
    if (message.id.isEmpty() || message.id.size() > 256 || message.senderIdentity.isEmpty() ||
        message.senderIdentity.size() > 512 || message.body.toUtf8().size() > MaxMessageBytes) return Change::Ignored;
    if (message.senderName.isEmpty()) message.senderName = message.senderIdentity;
    if (message.deleted) message.body.clear();
    for (int row = 0; row < m_messages.size(); ++row) {
        auto& previous = m_messages[row];
        if (previous.id != message.id || previous.senderIdentity != message.senderIdentity) continue;
        const auto revision = message.editTimestamp > 0 ? message.editTimestamp
                            : message.deleted ? message.timestamp : 0;
        if (!revision || revision <= previous.editTimestamp) return Change::Ignored;
        message.editTimestamp = revision;
        message.timestamp = previous.timestamp;
        message.isLocal = previous.isLocal;
        previous = std::move(message);
        emit dataChanged(index(row), index(row));
        return Change::Updated;
    }
    if (m_messages.size() == MaxMessages) {
        beginRemoveRows({}, 0, 0);
        m_messages.removeFirst();
        endRemoveRows();
    }
    const auto row = m_messages.size();
    beginInsertRows({}, row, row);
    m_messages.append(std::move(message));
    endInsertRows();
    emit countChanged();
    return Change::Added;
}
void ChatModel::clear() {
    if (m_messages.isEmpty()) return;
    beginResetModel();
    m_messages.clear();
    endResetModel();
    emit countChanged();
}
