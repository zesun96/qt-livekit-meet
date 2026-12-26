// Optional on-device check for a local test build. No fixture is shipped by CI.
#include "meeting/MeetingController.h"

#include <QCoreApplication>
#include <QDateTime>
#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QQmlApplicationEngine>
#include <QQmlComponent>
#include <QQuickItem>
#include <QQuickWindow>
#include <QTimer>

void runDeviceRoomTest(MeetingController& controller, QQmlApplicationEngine& engine) {
    const auto directory = QCoreApplication::applicationDirPath();
    const bool capture = QFile::exists(directory + "/MeetCaptureTest.json");
    QFile file(directory + (capture ? "/MeetCaptureTest.json" : "/MeetObserver.json"));
    if (!file.open(QIODevice::ReadOnly) || file.size() > 8192 || engine.rootObjects().isEmpty()) return;
    const auto config = QJsonDocument::fromJson(file.readAll()).object();
    const auto token = config["token"].toString();
    const auto parts = token.split('.');
    if (parts.size() != 3) return;

    // These are safety checks on the test fixture. LiveKit authenticates the JWT.
    const auto payload = QJsonDocument::fromJson(
        QByteArray::fromBase64(parts[1].toLatin1(), QByteArray::Base64UrlEncoding)).object();
    const auto grant = payload["video"].toObject();
    const auto remaining = payload["exp"].toInteger() - QDateTime::currentSecsSinceEpoch();
    if (remaining <= 0 || remaining > 300 || grant["canPublishData"].toBool(true) ||
        !grant["roomJoin"].toBool() || grant["room"].toString() != "test") return;
    if (capture) {
        // Only the normal on-screen controls can start the camera and microphone.
        const auto sources = grant["canPublishSources"].toArray();
        if (!grant["canPublish"].toBool() || grant["canSubscribe"].toBool(true) ||
            sources.size() != 2 || !sources.contains("camera") || !sources.contains("microphone")) return;
    } else if (grant["canPublish"].toBool(true) || !grant["canSubscribe"].toBool()) {
        return;
    }
    auto* window = qobject_cast<QQuickWindow*>(engine.rootObjects().first());
    if (!window) return;
    controller.setAudioPlaybackEnabled(false);
    controller.join(config["url"].toString(), token);
    auto* timer = new QTimer(&engine);
    QObject::connect(timer, &QTimer::timeout, &engine,
                     [timer, &controller, &engine, window, ticks = 0, peers = 0, streams = 0,
                      joined = false, chat = false, capture, camera = false, mic = false]() mutable {
        if (controller.connectionState() == "connected" && controller.roomName() == "test") {
            joined = true;
            camera |= controller.cameraEnabled();
            mic |= controller.microphoneEnabled();
            auto* model = controller.participants();
            peers = qMax(peers, model->rowCount() - 1);
            int decoded = 0;
            for (int i = 0; i < model->rowCount(); ++i) {
                auto idx = model->index(i);
                if (model->data(idx, ParticipantModel::IsLocalRole).toBool()) continue;
                for (int role : {ParticipantModel::VideoTrackRole, ParticipantModel::ScreenTrackRole}) {
                    const auto sid = model->data(idx, role).toString();
                    if (!sid.isEmpty() && controller.videoFrames()->get(sid)) ++decoded;
                }
            }
            streams = qMax(streams, decoded);
            chat |= controller.messages()->count() > 0;
        }
        if (joined && !controller.meetingVisible()) {
            timer->stop();
            return;
        }
        if (++ticks < (capture ? 240 : 100) && controller.connectionState() != "failed") return;
        timer->stop();
        controller.leave();
        QQmlComponent component(&engine);
        component.setData(R"(
            import QtQuick
            Rectangle {
                color: "#172622"
                anchors.centerIn: parent
                width: parent ? parent.width - 24 : 0
                height: 172
                z: 1000
                property alias message: label.text
                Text { id: label; anchors.centerIn: parent; font.pixelSize: 17; color: "white" }
                TapHandler { onTapped: parent.visible = false }
            })", QUrl());
        auto* report = qobject_cast<QQuickItem*>(component.create());
        if (!report) return;
        report->setParent(window);
        report->setParentItem(window->contentItem());
        if (capture) {
            report->setProperty("message", QString("Room test: %1\nCamera enabled: %2\nMic enabled: %3")
                .arg(joined ? "connected" : "failed").arg(camera ? "yes" : "no").arg(mic ? "yes" : "no"));
            return;
        }
        report->setProperty("message", QString("Room test: %1\nRemote participants: %2\nDecoded video tracks: %3\nChat received: %4")
            .arg(joined ? "connected" : "failed").arg(peers).arg(streams).arg(chat ? "yes" : "no"));
    });
    timer->start(250);
}
