#pragma once

#include <QObject>
#include <QVariantList>

class ApplicationInfo final : public QObject {
    Q_OBJECT
    Q_PROPERTY(QString name READ name CONSTANT)
    Q_PROPERTY(QString version READ version CONSTANT)
    Q_PROPERTY(QVariantList dependencies READ dependencies CONSTANT)
public:
    using QObject::QObject;
    QString name() const { return QStringLiteral("Qt LiveKit Meet"); }
    QString version() const;
    QVariantList dependencies() const;
    QString versionReport() const;
};
