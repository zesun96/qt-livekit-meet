#pragma once

#include <QObject>
#include <QString>

// SDK boundary. Implement asynchronous room lifecycle and callback dispatch
// here, keeping SDK types out of QML and the presentation controller.
class LiveKitSession final : public QObject {
    Q_OBJECT

public:
    explicit LiveKitSession(QObject* parent = nullptr);
    QString sdkVersion() const;
    void join(const QString& url, const QString& token);

signals:
    void errorOccurred(const QString& message);
};
