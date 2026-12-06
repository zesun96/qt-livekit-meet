#pragma once
#include "models/ParticipantModel.h"
#include "media/VideoFrames.h"
#include <QObject>
#include <QString>
#include <QThread>
#include <QVariantList>
#include <functional>
#include <atomic>

struct MeetingMediaState {
    bool microphone = false;
    bool camera = false;
    bool canPublishMicrophone = false;
    bool canPublishCamera = false;
    bool playback = true;
    QString inputDevice;
    QString outputDevice;
    QString cameraDevice;
    bool operator==(const MeetingMediaState&) const = default;
};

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
    VideoFrames* videoFrames() { return &m_videoFrames; }
    const MeetingMediaState& media() const { return m_media; }
    bool mediaBusy() const { return m_mediaBusy; }
    quint64 playedAudioFrames() const { return m_playedAudioFrames.load(); }
    QVariantList audioInputs() const { return m_audioInputs; }
    QVariantList audioOutputs() const { return m_audioOutputs; }
    QVariantList cameras() const { return m_cameras; }
    void refreshDevices();
    void setMicrophoneEnabled(bool enabled);
    void setCameraEnabled(bool enabled);
    void setAudioPlaybackEnabled(bool enabled);
    void selectDevice(const QString& kind, const QString& id);
signals:
    void stateChanged(LiveKitSession::State state);
    void participantsChanged(const QString& roomName, const QList<MeetingParticipant>& participants);
    void errorOccurred(const QString& message);
    void mediaChanged();
    void devicesChanged();
private:
    struct Backend;
    void setState(State state);
    void runMedia(std::function<QString(Backend&)> action);
    VideoFrames m_videoFrames;
    MeetingMediaState m_media;
    bool m_mediaBusy = false;
    QVariantList m_audioInputs;
    QVariantList m_audioOutputs;
    QVariantList m_cameras;
    Backend* m_backend;
    QThread m_thread;
    std::atomic<quint64> m_generation{0};
    std::atomic<quint64> m_playedAudioFrames{0};
    State m_state = State::Disconnected;
};
