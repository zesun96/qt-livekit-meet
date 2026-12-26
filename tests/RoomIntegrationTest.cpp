#include "meeting/MeetingController.h"
#include <QCoreApplication>
#include <QElapsedTimer>
#include <QThread>
#include <functional>
#include <iostream>

static bool waitFor(const std::function<bool()>& condition, int timeout = 15000) {
    QElapsedTimer timer;
    timer.start();
    while (!condition() && timer.elapsed() < timeout) {
        QCoreApplication::processEvents(QEventLoop::AllEvents, 20);
        QThread::msleep(10);
    }
    return condition();
}

int main(int argc, char* argv[]) {
    QCoreApplication app(argc, argv);
    const auto url = qEnvironmentVariable("MEET_TEST_URL");
    const auto tokenA = qEnvironmentVariable("MEET_TEST_TOKEN_A");
    const auto tokenB = qEnvironmentVariable("MEET_TEST_TOKEN_B");
    if (url.isEmpty() || tokenA.isEmpty() || tokenB.isEmpty()) {
        std::cout << "SKIP: set MEET_TEST_URL and two tokens for distinct identities in one room.\n";
        return 77;
    }
    MeetingController a, b;
    const auto connected = [](MeetingController& c) { return c.connectionState() == "connected"; };
    const auto empty = [](MeetingController& c) {
        return c.connectionState() == "disconnected" && !c.meetingVisible() &&
               c.participants()->rowCount() == 0 && c.roomName().isEmpty();
    };
    for (int cycle = 0; cycle < 3; ++cycle) {
        a.join(url, tokenA);
        b.join(url, tokenB);
        if (!waitFor([&] { return connected(a) && connected(b) &&
            a.participants()->rowCount() == 2 && b.participants()->rowCount() == 2; })) {
            std::cerr << "Two-client participant synchronization failed in cycle " << cycle + 1
                      << ", A " << a.connectionState().toStdString() << " (" << a.participants()->rowCount()
                      << "), B " << b.connectionState().toStdString() << " (" << b.participants()->rowCount()
                      << ")\n";
            return 1;
        }
        if (a.roomName().isEmpty() || a.roomName() != b.roomName()) return 2;
        if (!waitFor([&] {
            return a.participants()->data(a.participants()->index(0), ParticipantModel::DisplayNameRole) == "Token A" &&
                   b.participants()->data(b.participants()->index(0), ParticipantModel::DisplayNameRole) == "Token B";
        })) return 12;
        for (auto* controller : {&a, &b}) {
            auto* model = controller->participants();
            int localCount = 0;
            for (int row = 0; row < model->rowCount(); ++row) {
                localCount += model->data(model->index(row), ParticipantModel::IsLocalRole).toBool();
            }
            if (localCount != 1) return 3;
        }
        // Repeated Join/Preview actions must not replace an active room.
        a.join(url, tokenB);
        a.preview("Unexpected", "Unexpected");
        if (!connected(a) || a.inPreview()) return 4;
        b.leave();
        if (!waitFor([&] { return empty(b) && a.participants()->rowCount() == 1; })) return 5;
        a.leave();
        if (!waitFor([&] { return empty(a); })) return 6;
        std::cout << "Join/leave cycle " << cycle + 1 << " passed\n";
    }
    // Cancel while Connect is queued/in progress. Old callbacks must not revive the meeting.
    a.join(url, tokenA);
    a.leave();
    if (!waitFor([&] { return empty(a); })) return 7;
    a.preview("Preview after cancel", "Preview");
    QElapsedTimer settle;
    settle.start();
    if (!waitFor([&] { return settle.elapsed() >= 300; }, 1000) || !a.inPreview() ||
        a.participants()->rowCount() != 1) return 8;
    a.leave();
    a.join(url, "invalid-test-token");
    if (!waitFor([&] { return a.connectionState() == "failed"; }) || a.meetingVisible() ||
        a.errorMessage().isEmpty() || a.participants()->rowCount() != 0) return 9;
    a.preview("After failure", "Alice");
    a.leave();
    if (!empty(a)) return 19;
    // A failed attempt can be retried with valid credentials.
    a.join(url, tokenA);
    if (!waitFor([&] { return connected(a) && a.participants()->rowCount() == 1; })) return 10;
    a.leave();
    if (!waitFor([&] { return empty(a); })) return 11;
    b.join(url, tokenB);
    if (!waitFor([&] { return connected(b); })) return 13;
    {
        MeetingController closing;
        closing.join(url, tokenA);
        if (!waitFor([&] { return connected(closing) && b.participants()->rowCount() == 2; })) return 14;
        // Destroy the controller while still connected, as on application close.
    }
    if (!waitFor([&] { return b.participants()->rowCount() == 1; })) return 15;
    {
        MeetingController replacement;
        replacement.join(url, tokenB);
        if (!waitFor([&] { return connected(replacement) && b.connectionState() == "failed"; }) ||
            b.meetingVisible() || b.participants()->rowCount() != 0 || b.errorMessage().isEmpty()) return 17;
        replacement.leave();
        if (!waitFor([&] { return empty(replacement); })) return 18;
    }
    b.leave();
    if (!waitFor([&] { return empty(b); })) return 16;
    std::cout << "Cancellation, failed credentials, retry, close and server disconnection passed\n";
    return 0;
}
