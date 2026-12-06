#include "meeting/MeetingController.h"

#include <QGuiApplication>
#include <QQmlApplicationEngine>
#include <QQmlContext>
#include <QQuickStyle>
#include <QTimer>
#include <QtQml/qqml.h>

int main(int argc, char* argv[]) {
    QGuiApplication app(argc, argv);
    QCoreApplication::setApplicationName("Qt LiveKit Meet");
    QCoreApplication::setOrganizationName("QtLiveKitMeet");
    QQuickStyle::setStyle("Basic");

    qmlRegisterUncreatableType<MeetingController>(
        "Meet.Backend", 1, 0, "MeetingController", "Provided by the application");
    qmlRegisterUncreatableType<ParticipantModel>(
        "Meet.Backend", 1, 0, "ParticipantModel", "Owned by MeetingController");

    MeetingController controller;
    QQmlApplicationEngine engine;
    const bool smokeTest = app.arguments().contains("--smoke-test");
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
        // Exercise both Loader branches without contacting a server or devices.
        QTimer::singleShot(100, &app, [&] {
            if (engine.rootObjects().isEmpty() ||
                !engine.rootObjects().first()->findChild<QObject*>("joinPage")) {
                app.exit(2);
                return;
            }
            controller.preview("Smoke test", "Local participant");
            QTimer::singleShot(100, &app, [&] {
                if (!engine.rootObjects().first()->findChild<QObject*>("meetingPage") ||
                    controller.participants()->rowCount() != 1) {
                    app.exit(3);
                    return;
                }
                controller.leave();
                QTimer::singleShot(100, &app, [&] {
                    const bool returned = engine.rootObjects().first()->findChild<QObject*>("joinPage");
                    app.exit(returned && !qmlWarnings ? 0 : 4);
                });
            });
        });
    }
    return app.exec();
}
