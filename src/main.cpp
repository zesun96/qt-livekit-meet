#include "meeting/MeetingController.h"
#include "media/VideoView.h"
#include "platform/MobileActions.h"
#include "app/ApplicationInfo.h"

#include <QCommandLineParser>
#include <QGuiApplication>
#include <QIcon>
#include <QQmlApplicationEngine>
#include <QQmlContext>
#include <QQuickStyle>
#include <QQuickItem>
#include <QQuickWindow>
#include <QTimer>
#include <QTextStream>
#include <QtQml/qqml.h>
#include <functional>

#ifdef MEET_IOS_OBSERVER_TEST
void runDeviceRoomTest(MeetingController& controller, QQmlApplicationEngine& engine);
#endif

namespace {
QQuickItem* findItem(QQuickItem* item, const QString& name) {
    if (item->objectName() == name) return item;
    for (auto* child : item->childItems()) {
        if (auto* found = findItem(child, name)) return found;
    }
    return nullptr;
}
}

int main(int argc, char* argv[]) {
    QGuiApplication app(argc, argv);
    QCoreApplication::setApplicationName("Qt LiveKit Meet");
    QCoreApplication::setOrganizationName("QtLiveKitMeet");
    ApplicationInfo applicationInfo;
    QCoreApplication::setApplicationVersion(applicationInfo.version());
    QGuiApplication::setWindowIcon(QIcon(":/branding/app-icon.png"));
    QQuickStyle::setStyle("Basic");

    QCommandLineParser parser;
    parser.setApplicationDescription("Video meetings with LiveKit.\n\n" + applicationInfo.versionReport());
    parser.addHelpOption();
    parser.addVersionOption();
    parser.addOption({"dependency-versions", "Print application and dependency versions and exit."});
    parser.addOption({"mobile", "Open the phone layout on desktop."});
    parser.addOption({"preview", "Open the offline meeting layout for UI testing."});
    parser.addOption({"smoke-test", "Run the UI smoke test and exit."});
    parser.process(app);
    if (parser.isSet("dependency-versions")) {
        QTextStream(stdout) << applicationInfo.versionReport();
        return 0;
    }
#if defined(Q_OS_ANDROID) || defined(Q_OS_IOS)
    const bool mobile = true;
#else
    const bool mobile = parser.isSet("mobile");
#endif
    const bool previewMode = parser.isSet("preview");
    const bool smokeTest = parser.isSet("smoke-test");
    const bool documentation = smokeTest && qEnvironmentVariableIntValue("MEET_TEST_DOCUMENTATION") == 1;
    const QString previewName = documentation ? "Taylor" : "Local participant";

    qmlRegisterUncreatableType<MeetingController>(
        "Meet.Backend", 1, 0, "MeetingController", "Provided by the application");
    qmlRegisterUncreatableType<ParticipantModel>(
        "Meet.Backend", 1, 0, "ParticipantModel", "Owned by MeetingController");
    qmlRegisterUncreatableType<VideoFrames>(
        "Meet.Backend", 1, 0, "VideoFrames", "Owned by MeetingController");
    qmlRegisterUncreatableType<ChatModel>(
        "Meet.Backend", 1, 0, "ChatModel", "Owned by MeetingController");
    qmlRegisterUncreatableType<ApplicationInfo>(
        "Meet.Backend", 1, 0, "ApplicationInfo", "Provided by the application");
    qmlRegisterType<VideoView>("Meet.Backend", 1, 0, "VideoView");

    MeetingController controller;
    MobileActions phone(controller);
    if (mobile && previewMode) phone.preview();
    if (!mobile && previewMode) controller.preview(documentation ? "Team meeting" : "Preview", previewName);
    if (!mobile && previewMode && smokeTest) {
        VideoPixels pixels{320, 180, 0, QByteArray(320 * 180 * 4, Qt::Uninitialized)};
        for (int y = 0; y < pixels.height; ++y) {
            for (int x = 0; x < pixels.width; ++x) {
                auto* p = reinterpret_cast<unsigned char*>(pixels.rgba.data()) + (y * pixels.width + x) * 4;
                p[0] = x * 255 / pixels.width; p[1] = y * 255 / pixels.height; p[2] = 100; p[3] = 255;
            }
        }
        controller.videoFrames()->put("preview-screen", pixels);
        controller.videoFrames()->put("preview-video", std::move(pixels));
        MeetingParticipant participant{"local-preview", previewName, true,
                                       false, false, true, "preview-video", true, "preview-screen"};
        participant.sid = "PA_demo";
        participant.connectionQuality = 4;
        participant.rtcTracks = {QVariantMap{{"sid", "TR_demo"}, {"source", "Camera"}, {"kind", "video"},
            {"direction", "send"}, {"status", "Published"}, {"streams", QVariantList{QVariantMap{
                {"id", "outbound-demo"}, {"codec", "video/VP8"}, {"bitrateBps", 1250000.0},
                {"rttMs", 24.0}, {"resolution", "640 × 360"}, {"fps", 15.0}}}}}};
        controller.participants()->synchronize({participant});
        controller.selectScreenShare("preview-screen");
        controller.messages()->upsert({"preview-1", "alex", "Alex", documentation ? "Can you see my screen?" : "Hello! <b>This is plain text.</b>", 1000});
        controller.messages()->upsert({"preview-2", "local-preview", previewName, documentation ? "Yes, the shared screen is visible." : "Welcome to the meeting.", 2000, 0, false, true});
        controller.setChatOpen(true);
    }
    QQmlApplicationEngine engine;
    bool qmlWarnings = false;
    if (smokeTest) {
        QObject::connect(&engine, &QQmlEngine::warnings, &app,
                         [&](const QList<QQmlError>&) { qmlWarnings = true; });
    }
    engine.rootContext()->setContextProperty("meetingController", &controller);
    engine.rootContext()->setContextProperty("mobileActions", &phone);
    engine.rootContext()->setContextProperty("applicationInfo", &applicationInfo);
    QObject::connect(&engine, &QQmlApplicationEngine::objectCreationFailed,
                     &app, [] { QCoreApplication::exit(1); }, Qt::QueuedConnection);
    engine.loadFromModule("QtLiveKitMeet", mobile ? "MobileMain" : "Main");
    if (mobile && smokeTest) {
        auto* window = engine.rootObjects().isEmpty() ? nullptr :
            qobject_cast<QQuickWindow*>(engine.rootObjects().first());
        if (!window) return 29;
        QTimer::singleShot(450, &app, [&, window] {
            if (!window->findChild<QObject*>(previewMode ? "mobileMeeting" : "mobileJoin")) {
                app.exit(30); return;
            }
            const auto path = qEnvironmentVariable("MEET_MOBILE_SCREENSHOT");
            if (!path.isEmpty() && !window->grabWindow().save(path)) { app.exit(31); return; }
            if (previewMode) {
                if (controller.participants()->rowCount() != 4 || !controller.inPreview()) {
                    app.exit(32); return;
                }
                auto* tile = findItem(window->contentItem(), "mobileParticipant");
                auto* dialog = window->findChild<QObject*>("participantStatisticsDialog");
                auto* report = window->findChild<QObject*>("participantRtcReport");
                if (!tile || !dialog || !report ||
                    !QMetaObject::invokeMethod(tile, "detailsRequested", Qt::DirectConnection)) {
                    app.exit(37); return;
                }
                // Keep the dialog open while a fresh model sample replaces the track list.
                MeetingParticipant update;
                update.identity = tile->property("identity").toString();
                update.displayName = tile->property("title").toString();
                update.isLocal = tile->property("local").toBool();
                update.rtcTracks = {QVariantMap{{"sid", "TR_updated"}, {"source", "Camera"},
                    {"kind", "video"}, {"direction", "send"}, {"status", "Published"}}};
                controller.participants()->synchronize({update});
                if (!dialog->property("visible").toBool() ||
                    !report->property("text").toString().contains("TR_updated")) {
                    app.exit(38); return;
                }
                QMetaObject::invokeMethod(dialog, "close");
                controller.setChatOpen(true);
                window->resize(844, 390);
            } else {
                auto* url = window->findChild<QObject*>("mobileUrl");
                auto* token = window->findChild<QObject*>("mobileToken");
                auto* join = window->findChild<QObject*>("mobileJoinButton");
                if (!url || !token || !join) { app.exit(33); return; }
                url->setProperty("text", "invalid-url");
                token->setProperty("text", "dummy");
                QMetaObject::invokeMethod(join, "clicked", Qt::DirectConnection);
                if (controller.errorMessage().isEmpty() || !token->property("text").toString().isEmpty()) {
                    app.exit(34); return;
                }
                phone.preview();
            }
        });
        QTimer::singleShot(780, &app, [&, window] {
            if (!controller.inPreview() || !window->findChild<QObject*>("mobileMeeting")) {
                app.exit(35); return;
            }
            if (previewMode) {
                auto* draft = window->findChild<QObject*>("chatDraft");
                if (!draft || draft->property("enabled").toBool() ||
                    !draft->property("placeholderText").toString().contains("Read-only")) {
                    app.exit(39); return;
                }
            }
            controller.leave();
        });
        QTimer::singleShot(1000, &app, [&, window] {
            app.exit(!qmlWarnings && !controller.meetingVisible() &&
                     window->findChild<QObject*>("mobileJoin") ? 0 : 36);
        });
    } else if (smokeTest) {
        auto* root = engine.rootObjects().isEmpty() ? nullptr : engine.rootObjects().first();
        auto* about = root ? root->findChild<QObject*>("aboutDialog") : nullptr;
        auto* aboutVersion = about ? about->findChild<QObject*>("aboutVersion") : nullptr;
        auto* dependencies = about ? about->findChild<QObject*>("aboutDependencies") : nullptr;
        if (!about || !aboutVersion || !dependencies || !root->findChild<QObject*>("aboutAction")) return 20;
        QMetaObject::invokeMethod(about, "open");
        QTimer::singleShot(100, &app, [&, about, aboutVersion, dependencies] {
            if (!about->property("visible").toBool() || aboutVersion->property("text").toString() != applicationInfo.version() ||
                dependencies->property("count").toInt() != applicationInfo.dependencies().size()) {
                app.exit(21); return;
            }
            const auto screenshot = qEnvironmentVariable("MEET_TEST_ABOUT_SCREENSHOT");
            auto* window = qobject_cast<QQuickWindow*>(engine.rootObjects().first());
            if (!screenshot.isEmpty() && (!window || !window->grabWindow().save(screenshot))) { app.exit(8); return; }
            QMetaObject::invokeMethod(about, "close");
        });
        // Normal startup exercises the real join form without sending credentials.
        // --preview exercises the separate offline startup and exit path.
        QTimer::singleShot(250, &app, [&] {
            if (engine.rootObjects().isEmpty()) {
                app.exit(2);
                return;
            }
            if (previewMode) {
                if (!engine.rootObjects().first()->findChild<QObject*>("meetingPage") ||
                    !controller.inPreview() || controller.participants()->rowCount() != 1) {
                    app.exit(3);
                    return;
                }
                auto* window = qobject_cast<QQuickWindow*>(engine.rootObjects().first());
                // Repeater delegates belong to the visual tree, which can differ
                // from QObject ownership used by findChild().
                const std::function<VideoView*(QQuickItem*, const QString&)> findVideo = [&](QQuickItem* item, const QString& name) -> VideoView* {
                    if (auto* video = qobject_cast<VideoView*>(item); video && item->objectName() == name) return video;
                    for (auto* child : item->childItems()) {
                        if (auto* video = findVideo(child, name)) return video;
                    }
                    return nullptr;
                };
                auto* video = window ? findVideo(window->contentItem(), "participantVideo") : nullptr;
                auto* screen = window ? findVideo(window->contentItem(), "screenVideo") : nullptr;
                if (!video || !video->hasFrame() || !screen || !screen->hasFrame() || !controller.chatOpen()) {
                    app.exit(7);
                    return;
                }
                const auto capture = [window](const QString& suffix = {}) {
                    const auto path = qEnvironmentVariable("MEET_TEST_SCREENSHOT");
                    if (path.isEmpty()) return true;
                    const auto output = suffix.isEmpty() ? path : path + suffix + ".png";
                    return window && window->grabWindow().save(output);
                };
                if (!capture()) { app.exit(8); return; }
                auto* roomButton = engine.rootObjects().first()->findChild<QObject*>("roomStatisticsButton");
                auto* roomPopup = engine.rootObjects().first()->findChild<QObject*>("roomStatisticsPopup");
                auto* statsButton = findItem(window->contentItem(), "participantStatisticsButton");
                auto* statsDialog = statsButton ? statsButton->parent()->findChild<QObject*>("participantStatisticsDialog") : nullptr;
                auto* rtcReport = statsDialog ? statsDialog->findChild<QObject*>("participantRtcReport") : nullptr;
                if (!roomButton || !roomPopup || !statsButton || !statsDialog || !rtcReport) { app.exit(22); return; }
                QMetaObject::invokeMethod(roomButton, "clicked", Qt::DirectConnection);
                if (!roomPopup->property("visible").toBool() || !controller.roomStatistics().isEmpty()) { app.exit(23); return; }
                if (!capture("-room-statistics")) { app.exit(8); return; }
                QMetaObject::invokeMethod(roomPopup, "close");
                QMetaObject::invokeMethod(statsButton, "clicked", Qt::DirectConnection);
                const auto rtcText = rtcReport->property("text").toString();
                if (!statsDialog->property("visible").toBool() || !rtcText.contains("video/VP8") ||
                    !rtcText.contains("1.25 Mbps") || !rtcText.contains("TR_demo")) { app.exit(24); return; }
                if (!capture("-participant-statistics")) { app.exit(8); return; }
                QMetaObject::invokeMethod(statsDialog, "close");
                auto* draft = engine.rootObjects().first()->findChild<QObject*>("chatDraft");
                auto* send = engine.rootObjects().first()->findChild<QObject*>("chatSendButton");
                auto* chooser = engine.rootObjects().first()->findChild<QObject*>("screenSourceDialog");
                auto* sources = chooser ? chooser->findChild<QObject*>("screenSourceList") : nullptr;
                auto* confirm = chooser ? chooser->findChild<QObject*>("confirmScreenShare") : nullptr;
                auto* tabs = chooser ? chooser->findChild<QObject*>("screenSourceTabs") : nullptr;
                auto* audio = engine.rootObjects().first()->findChild<QObject*>("audioSettingsPopup");
                auto* camera = engine.rootObjects().first()->findChild<QObject*>("cameraSettingsPopup");
                auto* audioButton = engine.rootObjects().first()->findChild<QObject*>("audioSettingsButton");
                auto* cameraButton = engine.rootObjects().first()->findChild<QObject*>("cameraSettingsButton");
                if (!draft || !send || !sources || !confirm || !tabs || !audio || !camera || !audioButton || !cameraButton) {
                    app.exit(9);
                    return;
                }
                draft->setProperty("text", "Keep this draft");
                QMetaObject::invokeMethod(send, "clicked", Qt::DirectConnection);
                if (draft->property("text").toString() != "Keep this draft" || controller.messages()->count() != 2) {
                    app.exit(10);
                    return;
                }
                controller.clearError();
                // Device fixtures exercise the picker without enumerating or opening hardware.
                for (const auto* name : {"microphoneSelector", "speakerSelector", "cameraSelector"}) {
                    auto* selector = engine.rootObjects().first()->findChild<QObject*>(name);
                    if (!selector) { app.exit(13); return; }
                    selector->setProperty("model", QVariantList{
                        QVariantMap{{"id", ""}, {"label", "System default"}},
                        QVariantMap{{"id", "test-device"}, {"label", "USB device"}}});
                    selector->setProperty("selectedDevice", "test-device");
                    if (selector->property("currentIndex").toInt() != 1) { app.exit(18); return; }
                    selector->setProperty("model", QVariantList{
                        QVariantMap{{"id", "test-device"}, {"label", "USB device"}},
                        QVariantMap{{"id", ""}, {"label", "System default"}}});
                    if (selector->property("currentIndex").toInt() != 0) { app.exit(18); return; }
                }
                QMetaObject::invokeMethod(audioButton, "clicked", Qt::DirectConnection);
                QTimer::singleShot(100, &app, [&, audio, camera, cameraButton, chooser, sources, confirm, tabs, window, capture] {
                    if (!audio->property("visible").toBool() || !capture("-audio")) { app.exit(12); return; }
                    for (const auto* name : {"microphoneSelector", "speakerSelector", "speakerToggle"}) {
                        auto* device = audio->findChild<QObject*>(name);
                        if (!device || device->property("enabled").toBool()) { app.exit(13); return; }
                    }
                    QMetaObject::invokeMethod(audio, "close");
                    QMetaObject::invokeMethod(cameraButton, "clicked", Qt::DirectConnection);
                    QTimer::singleShot(100, &app, [&, camera, chooser, sources, confirm, tabs, window, capture] {
                        if (!camera->property("visible").toBool() || !camera->findChild<QObject*>("cameraSelector") || !capture("-camera")) {
                            app.exit(14); return;
                        }
                        QMetaObject::invokeMethod(camera, "close");
                        chooser->setProperty("sources", QVariantList{
                            QVariantMap{{"id", "test-screen"}, {"kind", "screen"}, {"name", "Display 1"}},
                            QVariantMap{{"id", "test-window"}, {"kind", "window"}, {"name", "Meeting notes"}},
                            QVariantMap{{"id", "test-window-2"}, {"kind", "window"}, {"name", "Project discussion"}}});
                        QMetaObject::invokeMethod(chooser, "open");
                        const auto fixture = controller.videoFrames()->get("preview-screen");
                        controller.screenPreviewFrames()->put("test-screen", *fixture);
                        controller.screenPreviewFrames()->put("test-window", *fixture);
                        QTimer::singleShot(100, &app, [&, chooser, sources, confirm, tabs, window, capture] {
                            if (sources->property("count").toInt() != 1 || !capture("-screens")) { app.exit(15); return; }
                            chooser->setProperty("selectedSource", "test-screen");
                            tabs->setProperty("currentIndex", 1);
                            if (!chooser->property("selectedSource").toString().isEmpty()) { app.exit(16); return; }
                            QTimer::singleShot(100, &app, [&, chooser, sources, confirm, window, capture] {
                                if (sources->property("count").toInt() != 2 || confirm->property("enabled").toBool() || !capture("-windows")) {
                                    app.exit(11); return;
                                }
                                QMetaObject::invokeMethod(chooser, "close");
                                if (controller.screenPreviewFrames()->get("test-screen") || controller.screenPreviewFrames()->get("test-window")) {
                                    app.exit(19); return;
                                }
                                window->resize(760, 600);
                                QTimer::singleShot(100, &app, [&, window, capture] {
                                    // Hidden native test windows need a frame to settle resized layouts.
                                    window->grabWindow();
                                    if (!capture("-narrow")) { app.exit(8); return; }
                                    qreal previousRight = 0;
                                    for (const auto* name : {"microphoneButton", "audioSettingsButton", "cameraButton", "cameraSettingsButton", "screenShareButton", "chatButton", "leaveButton"}) {
                                        auto* button = engine.rootObjects().first()->findChild<QQuickItem*>(name);
                                        if (!button) { app.exit(17); return; }
                                        const auto bounds = button->mapRectToScene(button->boundingRect());
                                        if (bounds.left() < previousRight || bounds.right() > window->width() || bounds.bottom() > window->height()) {
                                            QTextStream(stderr) << "Toolbar bounds: " << name << " [" << bounds.left() << ", " << bounds.right()
                                                << ", " << bounds.bottom() << "] window " << window->width() << "x" << window->height() << "\n";
                                            app.exit(17); return;
                                        }
                                        previousRight = bounds.right();
                                    }
                                    auto* page = findItem(window->contentItem(), "meetingPage");
                                    auto* stage = findItem(window->contentItem(), "participantStage");
                                    auto* speaker = findItem(window->contentItem(), "speakerLayoutButton");
                                    auto* grid = findItem(window->contentItem(), "gridLayoutButton");
                                    QList<MeetingParticipant> people;
                                    for (int i = 0; i < 82; ++i)
                                        people.append({QString::number(i), "Guest", false, i == 42});
                                    controller.participants()->synchronize(people);
                                    controller.selectScreenShare({});
                                    if (!page || !stage || !speaker || !grid ||
                                        page->property("pageCount").toInt() != 2 ||
                                        stage->property("columns").toInt() != 9 ||
                                        stage->property("rows").toInt() != 9) { app.exit(21); return; }
                                    page->setProperty("pageIndex", 1);
                                    if (stage->property("shown").toInt() != 1) { app.exit(22); return; }
                                    QMetaObject::invokeMethod(speaker, "clicked");
                                    if (page->property("featured").toInt() != 42) { app.exit(23); return; }
                                    QMetaObject::invokeMethod(grid, "clicked");
                                    if (page->property("featured").toInt() != -1) { app.exit(24); return; }
                                    controller.leave();
                                    QTimer::singleShot(100, &app, [&] {
                                        const bool returned = engine.rootObjects().first()->findChild<QObject*>("joinPage");
                                        app.exit(returned && !qmlWarnings ? 0 : 4);
                                    });
                                });
                            });
                        });
                    });
                });
                return;
            }
            auto* joinPage = engine.rootObjects().first()->findChild<QObject*>("joinPage");
            auto* url = joinPage ? joinPage->findChild<QObject*>("urlField") : nullptr;
            auto* token = joinPage ? joinPage->findChild<QObject*>("tokenField") : nullptr;
            auto* join = joinPage ? joinPage->findChild<QObject*>("joinButton") : nullptr;
            if (!url || !token || !join || controller.meetingVisible()) {
                app.exit(5);
                return;
            }
            const auto screenshot = qEnvironmentVariable("MEET_TEST_JOIN_SCREENSHOT");
            auto* window = qobject_cast<QQuickWindow*>(engine.rootObjects().first());
            if (!screenshot.isEmpty() && (!window || !window->grabWindow().save(screenshot))) { app.exit(8); return; }
            url->setProperty("text", "invalid-url");
            token->setProperty("text", "test-token-never-sent");
            const bool clicked = QMetaObject::invokeMethod(join, "clicked", Qt::DirectConnection);
            app.exit(clicked && token->property("text").toString().isEmpty() &&
                     !controller.errorMessage().isEmpty() && !controller.meetingVisible() &&
                     !qmlWarnings ? 0 : 6);
        });
    }
#ifdef MEET_IOS_OBSERVER_TEST
    if (!smokeTest && !previewMode) runDeviceRoomTest(controller, engine);
#endif
    const int result = app.exec();
    if (smokeTest && result == 0)
        QTextStream(stdout) << "Meet UI smoke test passed" << Qt::endl;
    return result;
}
