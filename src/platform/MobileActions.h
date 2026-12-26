#pragma once

#include <QObject>
#include <QString>
#include <memory>

class MeetingController;
namespace media_capture { class CameraCapture; }

// This object lives on the GUI thread. Only the frame callback runs on Camera2's worker.
class MobileActions final : public QObject {
    Q_OBJECT
    Q_PROPERTY(QString error READ error NOTIFY changed)
    Q_PROPERTY(bool previewing READ previewing NOTIFY changed)
    Q_PROPERTY(bool readyMic READ readyMic NOTIFY changed)
    Q_PROPERTY(bool busy READ busy NOTIFY changed)
    Q_PROPERTY(bool hasCapture READ hasCapture CONSTANT)
    Q_PROPERTY(bool front READ front NOTIFY changed)
public:
    explicit MobileActions(MeetingController& controller);
    ~MobileActions() override;
    QString error() const { return m_error; }
    bool previewing() const;
    bool readyMic() const { return m_readyMic; }
    bool busy() const { return m_asking; }
    bool hasCapture() const;
    bool front() const { return m_front; }
    Q_INVOKABLE void preview();
    Q_INVOKABLE void join(const QString& url, const QString& token);
    Q_INVOKABLE void toggleCamera();
    Q_INVOKABLE void toggleMicrophone();
    Q_INVOKABLE void flipCamera();
signals:
    void changed();
private:
    void request(bool camera);
    void approved(bool camera, bool inRoom);
    void stopPreview();
    void startNext();
    void syncBackground();
    bool m_backgroundActive = false;
    bool m_backgroundMic = false;
    bool m_hidden = false;
    void report(const QString& error);
    MeetingController& m_controller;
    QString m_error;
    bool m_readyMic = false;
    bool m_startMic = false;
    bool m_startCamera = false;
    bool m_front = true;
    bool m_asking = false;
    int m_epoch = 0;
#ifdef MEET_MOBILE_MEDIA
    std::unique_ptr<media_capture::CameraCapture> m_preview;
#endif
};
