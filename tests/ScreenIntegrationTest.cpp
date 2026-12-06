#include "meeting/MeetingController.h"
#include <QGuiApplication>
#include <QQuickWindow>
#include <QElapsedTimer>
#include <QThread>
#include <QUuid>
#include <functional>
#include <iostream>

static bool waitFor(const std::function<bool()>& condition, int timeout = 15000) {
    QElapsedTimer timer; timer.start();
    while (!condition() && timer.elapsed() < timeout) {
        QCoreApplication::processEvents(QEventLoop::AllEvents, 20);
        QThread::msleep(20);
    }
    return condition();
}
static bool greenFrame(const std::shared_ptr<const VideoPixels>& pixels) {
    if (!pixels || pixels->width < 200 || pixels->height < 100) return false;
    int red = 0, green = 0, blue = 0, count = 0;
    for (int y = pixels->height / 4; y < pixels->height * 3 / 4; y += 16) {
        for (int x = pixels->width / 4; x < pixels->width * 3 / 4; x += 16) {
            const auto* p = reinterpret_cast<const unsigned char*>(pixels->rgba.constData()) + (y * pixels->width + x) * 4;
            red += p[0]; green += p[1]; blue += p[2]; ++count;
        }
    }
    return count && green / count > 150 && red / count < 90 && blue / count < 150;
}
int main(int argc, char* argv[]) {
    if (qEnvironmentVariable("MEET_TEST_SCREEN_CAPTURE") != "1") {
        std::cout << "SKIP: controlled-window capture requires MEET_TEST_SCREEN_CAPTURE=1\n";
        return 77;
    }
    QGuiApplication app(argc, argv);
    app.setQuitOnLastWindowClosed(false);
    const auto url = qEnvironmentVariable("MEET_TEST_URL");
    const auto tokenA = qEnvironmentVariable("MEET_TEST_TOKEN_A");
    const auto tokenB = qEnvironmentVariable("MEET_TEST_TOKEN_B");
    if (url.isEmpty() || tokenA.isEmpty() || tokenB.isEmpty()) return 77;
    QQuickWindow window;
    const auto title = QString::fromUtf8(u8"Qt Meet \u5171\u4eab test ") + QUuid::createUuid().toString(QUuid::WithoutBraces);
    window.setTitle(title); window.resize(640, 360); window.setColor(QColor("#25c970"));
    window.show();
    if (!waitFor([&] { return window.isExposed(); })) return 1;
    MeetingController publisher, receiver;
    publisher.setAudioPlaybackEnabled(false); receiver.setAudioPlaybackEnabled(false);
    publisher.join(url, tokenA); receiver.join(url, tokenB);
    if (!waitFor([&] { return publisher.canPublishScreen() && receiver.connectionState() == "connected"; })) return 2;
    publisher.refreshScreenSources();
    if (!waitFor([&] { return !publisher.mediaBusy() && !publisher.screenSources().isEmpty(); })) return 3;
    QString sourceId;
    for (const auto& value : publisher.screenSources()) {
        const auto source = value.toMap();
        if (source.value("label").toString().contains(title) && source.value("id").toString().startsWith("window:")) {
            sourceId = source.value("id").toString(); break;
        }
    }
    if (sourceId.isEmpty()) { std::cerr << "The controlled test window was not enumerated\n"; return 4; }
    publisher.requestScreenPreviews({sourceId});
    if (!waitFor([&] { return greenFrame(publisher.screenPreviewFrames()->get(sourceId)); })) {
        std::cerr << "Controlled-window thumbnail failed\n"; return 11;
    }
    const auto thumbnail = publisher.screenPreviewFrames()->get(sourceId);
    if (thumbnail->width > 320 || thumbnail->height > 180 || publisher.screenSharing() ||
        publisher.mediaBusy() || !receiver.activeScreenTrack().isEmpty()) {
        std::cerr << "Preview must remain local, bounded and independent of publication\n"; return 12;
    }
    publisher.clearScreenPreviews();
    if (publisher.screenPreviewFrames()->get(sourceId) || !publisher.screenPreviewStates().isEmpty()) return 13;
    // Cancel during a new request. Late callback results must not restore cleared pixels.
    publisher.requestScreenPreviews({sourceId});
    publisher.clearScreenPreviews();
    QElapsedTimer cancellation; cancellation.start();
    while (cancellation.elapsed() < 500) {
        QCoreApplication::processEvents(QEventLoop::AllEvents, 20); QThread::msleep(20);
    }
    if (publisher.screenPreviewFrames()->get(sourceId) || !publisher.screenPreviewStates().isEmpty()) return 14;
    ScreenPreviews unavailable;
    unavailable.request({"window:missing-test-window"});
    if (!waitFor([&] { return unavailable.states().value("window:missing-test-window") == "unavailable"; })) return 15;
    publisher.startScreenShare("window:missing-test-window");
    if (!waitFor([&] { return !publisher.mediaBusy(); }) || publisher.screenSharing() || publisher.errorMessage().isEmpty()) return 5;
    publisher.startScreenShare(sourceId);
    if (!waitFor([&] {
        return !publisher.mediaBusy() && publisher.screenSharing() &&
            greenFrame(publisher.videoFrames()->get("local-screen")) &&
            greenFrame(receiver.videoFrames()->get(receiver.activeScreenTrack()));
    })) { std::cerr << "Controlled-window local/remote sharing failed\n"; return 6; }
    const auto firstTrack = receiver.activeScreenTrack();
    publisher.stopScreenShare();
    if (!waitFor([&] { return !publisher.mediaBusy() && !publisher.screenSharing() &&
        !publisher.videoFrames()->get("local-screen") && receiver.activeScreenTrack().isEmpty() &&
        !receiver.videoFrames()->get(firstTrack); })) return 7;
    publisher.startScreenShare(sourceId);
    if (!waitFor([&] { return publisher.screenSharing() && !publisher.mediaBusy() &&
        greenFrame(receiver.videoFrames()->get(receiver.activeScreenTrack())); })) return 8;
    window.close();
    if (!waitFor([&] { return !publisher.screenSharing() && receiver.activeScreenTrack().isEmpty(); })) {
        std::cerr << "Closing the shared source did not stop sharing\n"; return 9;
    }
    publisher.leave(); receiver.leave();
    if (!waitFor([&] { return publisher.connectionState() == "disconnected" && receiver.connectionState() == "disconnected"; })) return 10;
    std::cout << "Local thumbnails, cancellation, unavailable sources, screen frames and source-close cleanup passed\n";
    return 0;
}
