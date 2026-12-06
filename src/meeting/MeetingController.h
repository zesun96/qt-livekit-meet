#pragma once

#include "LiveKitSession.h"
#include "models/ParticipantModel.h"

#include <QObject>
#include <QString>

class MeetingController final : public QObject {
    Q_OBJECT
    Q_PROPERTY(bool inPreview READ inPreview NOTIFY stateChanged)
    Q_PROPERTY(bool meetingVisible READ meetingVisible NOTIFY stateChanged)
    Q_PROPERTY(bool livekitAvailable READ livekitAvailable CONSTANT)
    Q_PROPERTY(QString connectionState READ connectionState NOTIFY stateChanged)
    Q_PROPERTY(QString statusText READ statusText NOTIFY stateChanged)
    Q_PROPERTY(QString roomName READ roomName NOTIFY stateChanged)
    Q_PROPERTY(QString errorMessage READ errorMessage NOTIFY errorChanged)
    Q_PROPERTY(QString sdkVersion READ sdkVersion CONSTANT)
    Q_PROPERTY(ParticipantModel* participants READ participants CONSTANT)
    Q_PROPERTY(VideoFrames* videoFrames READ videoFrames CONSTANT)
    Q_PROPERTY(bool microphoneEnabled READ microphoneEnabled NOTIFY mediaChanged)
    Q_PROPERTY(bool cameraEnabled READ cameraEnabled NOTIFY mediaChanged)
    Q_PROPERTY(bool audioPlaybackEnabled READ audioPlaybackEnabled NOTIFY mediaChanged)
    Q_PROPERTY(bool canPublishMicrophone READ canPublishMicrophone NOTIFY mediaChanged)
    Q_PROPERTY(bool canPublishCamera READ canPublishCamera NOTIFY mediaChanged)
    Q_PROPERTY(bool mediaBusy READ mediaBusy NOTIFY mediaChanged)
    Q_PROPERTY(QVariantList audioInputs READ audioInputs NOTIFY devicesChanged)
    Q_PROPERTY(QVariantList audioOutputs READ audioOutputs NOTIFY devicesChanged)
    Q_PROPERTY(QVariantList cameras READ cameras NOTIFY devicesChanged)
    Q_PROPERTY(QString audioInputDevice READ audioInputDevice NOTIFY mediaChanged)
    Q_PROPERTY(QString audioOutputDevice READ audioOutputDevice NOTIFY mediaChanged)
    Q_PROPERTY(QString cameraDevice READ cameraDevice NOTIFY mediaChanged)

public:
    explicit MeetingController(QObject* parent = nullptr);
    bool inPreview() const { return m_inPreview; }
    bool meetingVisible() const;
    bool livekitAvailable() const { return m_session.available(); }
    QString connectionState() const;
    QString statusText() const;
    QString roomName() const { return m_roomName; }
    QString errorMessage() const { return m_errorMessage; }
    QString sdkVersion() const { return m_session.sdkVersion(); }
    ParticipantModel* participants() { return &m_participants; }
    VideoFrames* videoFrames() { return m_session.videoFrames(); }
    bool microphoneEnabled() const { return m_session.media().microphone; }
    bool cameraEnabled() const { return m_session.media().camera; }
    bool audioPlaybackEnabled() const { return m_session.media().playback; }
    bool canPublishMicrophone() const { return m_session.media().canPublishMicrophone; }
    bool canPublishCamera() const { return m_session.media().canPublishCamera; }
    bool mediaBusy() const { return m_session.mediaBusy(); }
    quint64 playedAudioFrames() const { return m_session.playedAudioFrames(); }
    QVariantList audioInputs() const { return m_session.audioInputs(); }
    QVariantList audioOutputs() const { return m_session.audioOutputs(); }
    QVariantList cameras() const { return m_session.cameras(); }
    QString audioInputDevice() const { return m_session.media().inputDevice; }
    QString audioOutputDevice() const { return m_session.media().outputDevice; }
    QString cameraDevice() const { return m_session.media().cameraDevice; }

    void preview(const QString& roomName, const QString& displayName);
    Q_INVOKABLE void join(const QString& url, const QString& token);
    Q_INVOKABLE void leave();
    Q_INVOKABLE void clearError();
    Q_INVOKABLE void refreshDevices() { m_session.refreshDevices(); }
    Q_INVOKABLE void setMicrophoneEnabled(bool enabled) { clearError(); m_session.setMicrophoneEnabled(enabled); }
    Q_INVOKABLE void setCameraEnabled(bool enabled) { clearError(); m_session.setCameraEnabled(enabled); }
    Q_INVOKABLE void setAudioPlaybackEnabled(bool enabled) { clearError(); m_session.setAudioPlaybackEnabled(enabled); }
    Q_INVOKABLE void selectDevice(const QString& kind, const QString& id) { clearError(); m_session.selectDevice(kind, id); }

signals:
    void stateChanged();
    void errorChanged();
    void mediaChanged();
    void devicesChanged();

private:
    void setError(const QString& message);
    LiveKitSession m_session;
    ParticipantModel m_participants;
    QString m_roomName;
    QString m_errorMessage;
    bool m_inPreview = false;
};
