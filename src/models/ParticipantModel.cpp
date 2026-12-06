#include "ParticipantModel.h"

ParticipantModel::ParticipantModel(QObject* parent) : QAbstractListModel(parent) {}

int ParticipantModel::rowCount(const QModelIndex& parent) const {
    return parent.isValid() || m_displayName.isEmpty() ? 0 : 1;
}

QVariant ParticipantModel::data(const QModelIndex& index, int role) const {
    if (!index.isValid() || index.model() != this || index.column() != 0 ||
        index.row() != 0 || m_displayName.isEmpty()) {
        return {};
    }
    switch (role) {
    case IdentityRole: return QStringLiteral("local-preview");
    case DisplayNameRole: return m_displayName;
    case IsLocalRole: return true;
    default: return {};
    }
}

QHash<int, QByteArray> ParticipantModel::roleNames() const {
    return {{IdentityRole, "identity"}, {DisplayNameRole, "displayName"},
            {IsLocalRole, "isLocal"}};
}

void ParticipantModel::setLocalParticipant(const QString& displayName) {
    beginResetModel();
    m_displayName = displayName;
    endResetModel();
}

void ParticipantModel::clear() {
    setLocalParticipant({});
}
