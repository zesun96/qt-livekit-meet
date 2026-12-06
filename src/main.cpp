#include "meeting/MeetingController.h"
#include "media/VideoView.h"

#include <QCommandLineParser>
#include <QGuiApplication>
#include <QIcon>
#include <QQmlApplicationEngine>
#include <QQmlContext>
#include <QQuickStyle>
#include <QQuickWindow>
#include <QTimer>
#include <QtQml/qqml.h>
#include <functional>

int main(int argc, char* argv[]) {
    QGuiApplication app(argc, argv);
    QCoreApplication::setApplicationName("Qt LiveKit Meet");
    QCoreApplication::setOrganizationName("QtLiveKitMeet");
    QGuiApplication::setWindowIcon(QIcon(":/branding/app-icon.png"));
    QQuickStyle::setStyle("Basic");

    QCommandLineParser parser;
    parser.addHelpOption();
    parser.addOption({"preview", "Open the offline meeting layout for UI testing."});
    parser.addOption({"smoke-test", "Run the UI smoke test and exit."});
    parser.process(app);
    const bool previewMode = parser.isSet("preview");
    const bool smokeTest = parser.isSet("smoke-test");

    qmlRegisterUncreatableType<MeetingController>(
        "Meet.Backend", 1, 0, "MeetingController", "Provided by the application");
    qmlRegisterUncreatableType<ParticipantModel>(
        "Meet.Backend", 1, 0, "ParticipantModel", "Owned by MeetingController");
    qmlRegisterUncreatableType<VideoFrames>(
        "Meet.Backend", 1, 0, "VideoFrames", "Owned by MeetingController");
    qmlRegisterUncreatableType<ChatModel>(
        "Meet.Backend", 1, 0, "ChatModel", "Owned by MeetingController");
    qmlRegisterType<VideoView>("Meet.Backend", 1, 0, "VideoView");

    MeetingController controller;
    if (previewMode) controller.preview("Preview", "Local participant");
    if (previewMode && smokeTest) {
        VideoPixels pixels{320, 180, 0, QByteArray(320 * 180 * 4, Qt::Uninitialized)};
        for (int y = 0; y < pixels.height; ++y) {
            for (int x = 0; x < pixels.width; ++x) {
                auto* p = reinterpret_cast<unsigned char*>(pixels.rgba.data()) + (y * pixels.width + x) * 4;
                p[0] = x * 255 / pixels.width; p[1] = y * 255 / pixels.height; p[2] = 100; p[3] = 255;
            }
        }
        controller.videoFrames()->put("preview-screen", pixels);
        controller.videoFrames()->put("preview-video", std::move(pixels));
        controller.participants()->synchronize({{"local-preview", "Local participant", true,
                                                false, false, true, "preview-video", true, "preview-screen"}});
        controller.selectScreenShare("preview-screen");
        controller.messages()->upsert({"preview-1", "alex", "Alex", "Hello! <b>This is plain text.</b>", 1000});
        controller.messages()->upsert({"preview-2", "local-preview", "Local participant", "Welcome to the meeting.", 2000, 0, false, true});
        controller.setChatOpen(true);
    }
    QQmlApplicationEngine engine;
    bool qmlWarnings = false;
    if (smokeTest) {
        QObject::connect(&engine, &QQmlEngine::warnings, &app,
                         [&](const QList<QQmlError>&) { qmlWarnings = true; });
    }
    engine.rootContext()->setContextProperty("meetingController", &controller);
    QObject::connect(&engine, &QQmlApplicationEngine::objectCreationFailed,
                     &app, [] { QCoreApplication::exit(1); }, Qt::QueuedConnection);
    engine.loadFromModule("QtLiveKitMeet", "Main");
    if (smokeTest) {
        // Normal startup exercises the real join form without sending credentials.
        // --preview exercises the separate offline startup and exit path.
        QTimer::singleShot(100, &app, [&] {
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
                                    if (!capture("-narrow")) { app.exit(8); return; }
                                    qreal previousRight = 0;
                                    for (const auto* name : {"microphoneButton", "audioSettingsButton", "cameraButton", "cameraSettingsButton", "screenShareButton", "chatButton", "leaveButton"}) {
                                        auto* button = engine.rootObjects().first()->findChild<QQuickItem*>(name);
                                        if (!button) { app.exit(17); return; }
                                        const auto bounds = button->mapRectToScene(button->boundingRect());
                                        if (bounds.left() < previousRight || bounds.right() > window->width() || bounds.bottom() > window->height()) {
                                            app.exit(17); return;
                                        }
                                        previousRight = bounds.right();
                                    }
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
            url->setProperty("text", "invalid-url");
            token->setProperty("text", "test-token-never-sent");
            const bool clicked = QMetaObject::invokeMethod(join, "clicked", Qt::DirectConnection);
            app.exit(clicked && token->property("text").toString().isEmpty() &&
                     !controller.errorMessage().isEmpty() && !controller.meetingVisible() &&
                     !qmlWarnings ? 0 : 6);
        });
    }
    return app.exec();
}
