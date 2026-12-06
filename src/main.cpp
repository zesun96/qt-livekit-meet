#include "meeting/MeetingController.h"
#include "media/VideoView.h"

#include <QCommandLineParser>
#include <QGuiApplication>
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
                const auto screenshot = qEnvironmentVariable("MEET_TEST_SCREENSHOT");
                if (!screenshot.isEmpty()) {
                    if (!window || !window->grabWindow().save(screenshot)) {
                        app.exit(8);
                        return;
                    }
                }
                auto* draft = engine.rootObjects().first()->findChild<QObject*>("chatDraft");
                auto* send = engine.rootObjects().first()->findChild<QObject*>("chatSendButton");
                auto* chooser = engine.rootObjects().first()->findChild<QObject*>("screenSourceDialog");
                auto* sources = chooser ? chooser->findChild<QObject*>("screenSourceList") : nullptr;
                auto* confirm = chooser ? chooser->findChild<QObject*>("confirmScreenShare") : nullptr;
                if (!draft || !send || !sources || !confirm) {
                    app.exit(9);
                    return;
                }
                draft->setProperty("text", "Keep this draft");
                QMetaObject::invokeMethod(send, "clicked", Qt::DirectConnection);
                if (draft->property("text").toString() != "Keep this draft" || controller.messages()->count() != 2) {
                    app.exit(10);
                    return;
                }
                sources->setProperty("model", QVariantList{QVariantMap{{"id", "test-window"}, {"label", "Window - Test source"}}});
                QMetaObject::invokeMethod(chooser, "open");
                QTimer::singleShot(100, &app, [&, chooser, confirm] {
                    if (confirm->property("enabled").toBool()) {
                        app.exit(11);
                        return;
                    }
                    QMetaObject::invokeMethod(chooser, "close");
                    controller.leave();
                    QTimer::singleShot(100, &app, [&] {
                        const bool returned = engine.rootObjects().first()->findChild<QObject*>("joinPage");
                        app.exit(returned && !qmlWarnings ? 0 : 4);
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
