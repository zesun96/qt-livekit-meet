#pragma once
#include "models/ParticipantModel.h"
#include <QObject>
#include <QString>
#include <QThread>

class LiveKitSession final : public QObject {
    Q_OBJECT
public:
    enum class State { Disconnected, Connecting, Connected, Reconnecting, Disconnecting, Failed };
    Q_ENUM(State)
    explicit LiveKitSession(QObject* parent = nullptr);
    ~LiveKitSession() override;
    QString sdkVersion() const;
    bool available() const;
    State state() const { return m_state; }
    void join(const QString& url, const QString& token);
    void leave();
signals:
    void stateChanged(LiveKitSession::State state);
    void participantsChanged(const QString& roomName, const QList<MeetingParticipant>& participants);
    void errorOccurred(const QString& message);
private:
    struct Backend;
    void setState(State state);
    Backend* m_backend;
    QThread m_thread;
    quint64 m_generation = 0;
    State m_state = State::Disconnected;
};
