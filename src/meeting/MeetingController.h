#pragma once

#include "LiveKitSession.h"
#include "models/ParticipantModel.h"

#include <QObject>
#include <QString>

class MeetingController final : public QObject {
    Q_OBJECT
    Q_PROPERTY(bool inPreview READ inPreview NOTIFY stateChanged)
    Q_PROPERTY(QString roomName READ roomName NOTIFY stateChanged)
    Q_PROPERTY(QString errorMessage READ errorMessage NOTIFY errorChanged)
    Q_PROPERTY(QString sdkVersion READ sdkVersion CONSTANT)
    Q_PROPERTY(ParticipantModel* participants READ participants CONSTANT)

public:
    explicit MeetingController(QObject* parent = nullptr);
    bool inPreview() const { return m_inPreview; }
    QString roomName() const { return m_roomName; }
    QString errorMessage() const { return m_errorMessage; }
    QString sdkVersion() const { return m_session.sdkVersion(); }
    ParticipantModel* participants() { return &m_participants; }

    Q_INVOKABLE void preview(const QString& roomName, const QString& displayName);
    Q_INVOKABLE void join(const QString& url, const QString& token);
    Q_INVOKABLE void leave();
    Q_INVOKABLE void clearError();

signals:
    void stateChanged();
    void errorChanged();

private:
    void setError(const QString& message);
    LiveKitSession m_session;
    ParticipantModel m_participants;
    QString m_roomName;
    QString m_errorMessage;
    bool m_inPreview = false;
};
