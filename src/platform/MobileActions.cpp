#include "platform/MobileActions.h"
#include "meeting/MeetingController.h"
#include <QPermissions>
#include <QGuiApplication>

#ifdef MEET_MOBILE_MEDIA
#include <media_capture/camera_capture.h>
#ifdef Q_OS_ANDROID
#include "AndroidCamera.h"
#include <QJniObject>
#include <QScreen>

namespace {
void updateDisplayRotation() {
    const QJniObject context = QNativeInterface::QAndroidApplication::context();
    if (!context.isValid()) return;
    const auto service = QJniObject::fromString(QStringLiteral("window"));
    const auto manager = context.callObjectMethod("getSystemService",
        "(Ljava/lang/String;)Ljava/lang/Object;", service.object());
    if (!manager.isValid()) return;
    const auto display = manager.callObjectMethod("getDefaultDisplay", "()Landroid/view/Display;");
    if (display.isValid()) AndroidCamera::displayDegrees = 90 * display.callMethod<jint>("getRotation");
}
}
#endif
#endif

#if defined(MEET_MOBILE_MEDIA) && defined(Q_OS_IOS)
void updateMeetingBackground(bool connected, bool background);
#endif

void MobileActions::syncBackground() {
#ifdef MEET_MOBILE_MEDIA
    const auto state = m_controller.connectionState();
    const bool active = state == "connected" || (m_backgroundActive && state == "reconnecting");
    const bool mic = active && m_controller.microphoneEnabled();
#ifdef Q_OS_ANDROID
    if (active && QGuiApplication::applicationState() != Qt::ApplicationActive) {
        m_hidden = true;
        return;
    }
    if (active == m_backgroundActive && mic == m_backgroundMic && !m_hidden) return;
    const QJniObject activity = QNativeInterface::QAndroidApplication::context();
    if (!activity.isValid() || !activity.className().endsWith("MeetActivity")) return;
    activity.callMethod<void>("updateMeeting", "(ZZ)V", jboolean(active), jboolean(mic));
    m_hidden = false;
#elif defined(Q_OS_IOS)
    updateMeetingBackground(active, m_hidden);
#endif
    m_backgroundActive = active;
    m_backgroundMic = mic;
#endif
}

MobileActions::MobileActions(MeetingController& controller) : m_controller(controller) {
    connect(&controller, &MeetingController::stateChanged, this, [this] {
        if (!m_controller.meetingVisible()) {
            ++m_epoch;
            m_startCamera = m_startMic = false;
            m_front = true;
            report({});
        }
        syncBackground();
        startNext();
    });
    connect(&controller, &MeetingController::mediaChanged, this, &MobileActions::syncBackground);
    connect(&controller, &MeetingController::mediaChanged, this, &MobileActions::startNext,
            Qt::QueuedConnection);
#ifdef MEET_MOBILE_MEDIA
#ifdef Q_OS_ANDROID
    updateDisplayRotation();
    if (auto* screen = QGuiApplication::primaryScreen()) {
        connect(screen, &QScreen::geometryChanged, this, updateDisplayRotation);
        connect(screen, &QScreen::orientationChanged, this, updateDisplayRotation);
    }
    const auto updateLens = [this] {
        if (!m_controller.cameraEnabled()) return;
        const auto cameras = m_controller.cameras();
        for (const auto& entry : cameras) {
            const auto camera = entry.toMap();
            if (camera["id"].toString() != m_controller.cameraDevice()) continue;
            m_front = camera["label"].toString().startsWith("Front camera ");
            emit changed();
            break;
        }
    };
    connect(&controller, &MeetingController::devicesChanged, this, updateLens);
    connect(&controller, &MeetingController::mediaChanged, this, updateLens);
#endif
    connect(qGuiApp, &QGuiApplication::applicationStateChanged, this, [this](auto state) {
        if (state == Qt::ApplicationActive) {
#ifdef Q_OS_IOS
            m_hidden = false;
#endif
            syncBackground();
            return;
        }
        if (state != Qt::ApplicationSuspended && state != Qt::ApplicationHidden) return;
        m_hidden = true;
        syncBackground();
        ++m_epoch;
        m_startCamera = m_startMic = m_readyMic = false;
        stopPreview();
        if (m_controller.cameraEnabled()) m_controller.setCameraEnabled(false);
        emit changed();
    });
#endif
}

MobileActions::~MobileActions() {
    stopPreview();
#if defined(MEET_MOBILE_MEDIA) && defined(Q_OS_IOS)
    updateMeetingBackground(false, false);
#elif defined(MEET_MOBILE_MEDIA) && defined(Q_OS_ANDROID)
    if (m_backgroundActive) {
        const QJniObject activity = QNativeInterface::QAndroidApplication::context();
        if (activity.isValid() && activity.className().endsWith("MeetActivity"))
            activity.callMethod<void>("updateMeeting", "(ZZ)V", jboolean(false), jboolean(false));
    }
#endif
}

bool MobileActions::hasCapture() const {
#ifdef MEET_MOBILE_MEDIA
    return true;
#else
    return false;
#endif
}

bool MobileActions::previewing() const {
#ifdef MEET_MOBILE_MEDIA
    return m_preview && m_preview->IsRunning();
#else
    return false;
#endif
}

void MobileActions::report(const QString& error) {
    m_error = error;
    emit changed();
}

void MobileActions::preview() {
    if (m_controller.meetingVisible() || m_asking) return;
    ++m_epoch;
    stopPreview();
    m_readyMic = false;
    report({});
    m_controller.preview(tr("Design review"), tr("You"));
    m_controller.participants()->synchronize({
        {"alex", "Alex Chen", false, true, true, false, {}, false, {}, "demo-1", 4},
        {"sam", "Sam Park", false, false, false, false, {}, false, {}, "demo-2", 3},
        {"maya", "Maya Patel", false, false, true, false, {}, false, {}, "demo-3", 4},
        {"local-preview", tr("You"), true, false, false, false, {}, false, {}, "demo-4", 4}});
    m_controller.messages()->upsert({"demo", "alex", "Alex Chen", tr("Welcome to the preview!"), 1000});
}

void MobileActions::stopPreview() {
#ifdef MEET_MOBILE_MEDIA
    m_preview.reset();
    m_controller.videoFrames()->remove("prejoin");
#endif
}

void MobileActions::join(const QString& url, const QString& token) {
    if (m_controller.meetingVisible() || m_asking) return;
    ++m_epoch;
    m_startCamera = previewing();
    m_startMic = m_readyMic;
    m_readyMic = false;
    stopPreview();
    report({});
    m_controller.join(url, token);
    if (!m_controller.meetingVisible()) m_startCamera = m_startMic = false;
}

void MobileActions::startNext() {
    if (m_controller.connectionState() != "connected" || m_controller.mediaBusy()) return;
    if (m_startCamera && m_controller.canPublishCamera()) {
        m_startCamera = false;
        m_controller.setCameraEnabled(true);
    } else if (m_startMic && m_controller.canPublishMicrophone()) {
        m_startMic = false;
        m_controller.setMicrophoneEnabled(true);
    }
}

void MobileActions::request(bool camera) {
    if (m_asking || m_controller.inPreview()) return;
    const bool inRoom = m_controller.meetingVisible();
    if (inRoom && m_controller.connectionState() != "connected") return;
    report({});
#if defined(Q_OS_ANDROID) || defined(Q_OS_IOS)
    QPermission permission = camera ? QPermission(QCameraPermission{}) : QPermission(QMicrophonePermission{});
    if (qApp->checkPermission(permission) != Qt::PermissionStatus::Granted) {
        m_asking = true;
        emit changed();
        qApp->requestPermission(permission, this, [this, epoch = m_epoch, camera, inRoom](const QPermission& p) {
            m_asking = false;
            emit changed();
            if (epoch != m_epoch || m_controller.meetingVisible() != inRoom) return;
            if (p.status() == Qt::PermissionStatus::Granted) approved(camera, inRoom);
            else report(camera ? tr("Allow camera access in Settings.") : tr("Allow microphone access in Settings."));
        });
        return;
    }
#endif
    approved(camera, inRoom);
}

void MobileActions::approved(bool camera, bool inRoom) {
    if (inRoom) {
        if (camera) m_controller.setCameraEnabled(true);
        else m_controller.setMicrophoneEnabled(true);
        return;
    }
    if (!camera) {
        m_readyMic = true;
        emit changed();
        return;
    }
#ifdef MEET_MOBILE_MEDIA
    media_capture::CameraCaptureConfig config;
#ifdef Q_OS_ANDROID
    config.device_id = AndroidCamera::preferredDevice();
    m_front = false;
    for (const auto& lens : media_capture::EnumerateCameraDevices()) {
        if (lens.id == config.device_id) m_front = lens.label.starts_with("Front camera ");
    }
#endif
    config.width = 640;
    config.height = 480;
    config.frames_per_second = 15;
    auto* frames = m_controller.videoFrames();
    m_preview = media_capture::CreateCameraCapture(config, [frames](const auto& view) {
#ifdef Q_OS_ANDROID
        const auto rotation = AndroidCamera::rotation(view);
#else
        const auto rotation = view.rotation_degrees;
#endif
        auto pixels = convertBgra({view.data, size_t(view.row_stride_bytes) * view.height},
                                  view.width, view.height, view.row_stride_bytes, rotation);
        if (!pixels.rgba.isEmpty()) frames->put("prejoin", std::move(pixels));
    });
    if (!m_preview || !m_preview->Start()) {
        stopPreview();
        report(tr("Camera preview unavailable."));
        return;
    }
    emit changed();
#endif
}

void MobileActions::toggleCamera() {
    if (m_controller.inPreview()) return;
    if (m_controller.cameraEnabled()) m_controller.setCameraEnabled(false);
    else if (previewing()) { stopPreview(); emit changed(); }
    else request(true);
}

void MobileActions::toggleMicrophone() {
    if (m_controller.inPreview()) return;
    if (m_controller.microphoneEnabled()) m_controller.setMicrophoneEnabled(false);
    else if (m_readyMic) { m_readyMic = false; emit changed(); }
    else request(false);
}

void MobileActions::flipCamera() {
    const auto devices = m_controller.cameras();
    if (m_controller.inPreview() || !m_controller.cameraEnabled() || devices.size() < 2) return;
    // Empty selection means the first (default) camera.
    int current = 0;
    for (int i = 0; i < devices.size(); ++i)
        if (devices[i].toMap()["id"].toString() == m_controller.cameraDevice()) current = i;
    const auto next = devices[(current + 1) % devices.size()].toMap();
    m_controller.selectDevice("camera", next["id"].toString());
#ifndef Q_OS_ANDROID
    m_front = !next["label"].toString().startsWith("Back");
    emit changed();
#endif
}
