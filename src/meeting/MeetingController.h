#pragma once

#include "LiveKitSession.h"
#include "media/ScreenPreviews.h"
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
    Q_PROPERTY(QVariantMap roomStatistics READ roomStatistics NOTIFY statisticsChanged)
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
    Q_PROPERTY(QVariantList cameraResolutions READ cameraResolutions NOTIFY mediaChanged)
    Q_PROPERTY(QVariantList cameraRates READ cameraRates NOTIFY mediaChanged)
    Q_PROPERTY(QString cameraResolution READ cameraResolution NOTIFY mediaChanged)
    Q_PROPERTY(int cameraFps READ cameraFps NOTIFY mediaChanged)
    Q_PROPERTY(QString cameraDevice READ cameraDevice NOTIFY mediaChanged)
    Q_PROPERTY(ChatModel* messages READ messages CONSTANT)
    Q_PROPERTY(bool chatOpen READ chatOpen NOTIFY chatStateChanged)
    Q_PROPERTY(int unreadMessages READ unreadMessages NOTIFY chatStateChanged)
    Q_PROPERTY(bool chatSending READ chatSending NOTIFY chatStateChanged)
    Q_PROPERTY(bool canSendChat READ canSendChat NOTIFY mediaChanged)
    Q_PROPERTY(bool screenPending READ screenPending NOTIFY mediaChanged)
    Q_PROPERTY(bool systemScreenPicker READ systemScreenPicker CONSTANT)
    Q_PROPERTY(bool screenSharing READ screenSharing NOTIFY mediaChanged)
    Q_PROPERTY(bool canPublishScreen READ canPublishScreen NOTIFY mediaChanged)
    Q_PROPERTY(QVariantList screenSources READ screenSources NOTIFY screenSourcesChanged)
    Q_PROPERTY(VideoFrames* screenPreviewFrames READ screenPreviewFrames CONSTANT)
    Q_PROPERTY(QVariantMap screenPreviewStates READ screenPreviewStates NOTIFY screenPreviewsChanged)
    Q_PROPERTY(QVariantList screenShares READ screenShares NOTIFY presentationChanged)
    Q_PROPERTY(QString activeScreenTrack READ activeScreenTrack NOTIFY presentationChanged)
    Q_PROPERTY(QString activePresenter READ activePresenter NOTIFY presentationChanged)

public:
    explicit MeetingController(QObject* parent = nullptr);
    bool inPreview() const { return m_inPreview; }
    bool meetingVisible() const;
    bool livekitAvailable() const { return m_session.available(); }
    QString connectionState() const;
    QString statusText() const;
    QVariantMap roomStatistics() const { return m_session.roomStatistics(); }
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
    QVariantList cameraResolutions() const { return m_session.media().cameraModes.choices(); }
    QVariantList cameraRates() const { return m_session.media().cameraModes.choices(cameraResolution()); }
    QString cameraResolution() const { return m_session.media().setting.resolution(); }
    int cameraFps() const { return m_session.media().setting.fps; }
    Q_INVOKABLE void selectCameraMode(const QString& resolution, int fps) {
        clearError();
        m_session.selectCameraMode(resolution, fps);
    }
    QString cameraDevice() const { return m_session.media().cameraDevice; }
    ChatModel* messages() { return &m_chat; }
    bool chatOpen() const { return m_chatOpen; }
    int unreadMessages() const { return m_unreadMessages; }
    bool chatSending() const { return m_session.chatSending(); }
    bool canSendChat() const { return m_session.media().canSendChat; }
    bool screenPending() const { return m_session.media().screenPending; }
    bool systemScreenPicker() const {
#if defined(Q_OS_LINUX) && !defined(Q_OS_ANDROID)
        return qgetenv("XDG_SESSION_TYPE") == "wayland" || !qgetenv("WAYLAND_DISPLAY").isEmpty();
#else
        return false;
#endif
    }
    bool screenSharing() const { return m_session.media().screenSharing; }
    bool canPublishScreen() const { return m_session.media().canPublishScreen; }
    QVariantList screenSources() const { return m_session.screenSources(); }
    VideoFrames* screenPreviewFrames() { return m_screenPreviews.frames(); }
    QVariantMap screenPreviewStates() const { return m_screenPreviews.states(); }
    QVariantList screenShares() const { return m_screenShares; }
    QString activeScreenTrack() const { return m_activeScreenTrack; }
    QString activePresenter() const;

    void preview(const QString& roomName, const QString& displayName);
    Q_INVOKABLE void join(const QString& url, const QString& token);
    Q_INVOKABLE void leave();
    Q_INVOKABLE void clearError();
    Q_INVOKABLE void refreshDevices() { m_session.refreshDevices(); }
    Q_INVOKABLE void setMicrophoneEnabled(bool enabled) { clearError(); m_session.setMicrophoneEnabled(enabled); }
    Q_INVOKABLE void setCameraEnabled(bool enabled) { clearError(); m_session.setCameraEnabled(enabled); }
    Q_INVOKABLE void setAudioPlaybackEnabled(bool enabled) { clearError(); m_session.setAudioPlaybackEnabled(enabled); }
    Q_INVOKABLE void selectDevice(const QString& kind, const QString& id) { clearError(); m_session.selectDevice(kind, id); }
    Q_INVOKABLE bool sendChatMessage(const QString& text) { clearError(); return m_session.sendChatMessage(text); }
    Q_INVOKABLE void setChatOpen(bool open);
    Q_INVOKABLE void refreshScreenSources() { clearScreenPreviews(); m_session.refreshScreenSources(); }
    Q_INVOKABLE void requestScreenPreviews(const QStringList& sources);
    Q_INVOKABLE void clearScreenPreviews() { m_screenPreviews.clear(); }
    Q_INVOKABLE void startScreenShare(const QString& sourceId) { clearScreenPreviews(); clearError(); m_session.startScreenShare(sourceId); }
    Q_INVOKABLE void stopScreenShare() { clearError(); m_session.stopScreenShare(); }
    Q_INVOKABLE void selectScreenShare(const QString& track);

signals:
    void stateChanged();
    void statisticsChanged();
    void errorChanged();
    void mediaChanged();
    void devicesChanged();
    void chatStateChanged();
    void chatMessageSent();
    void screenSourcesChanged();
    void screenPreviewsChanged();
    void presentationChanged();

private:
    void setError(const QString& message);
    void refreshPresentation();
    LiveKitSession m_session;
    ScreenPreviews m_screenPreviews;
    ParticipantModel m_participants;
    ChatModel m_chat;
    bool m_chatOpen = false;
    int m_unreadMessages = 0;
    QVariantList m_screenShares;
    QString m_activeScreenTrack;
    QString m_roomName;
    QString m_errorMessage;
    bool m_inPreview = false;
};
