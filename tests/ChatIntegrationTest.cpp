#include "meeting/MeetingController.h"
#include <livekit/core/livekit_client.h>
#include <QCoreApplication>
#include <QElapsedTimer>
#include <QThread>
#include <functional>
#include <algorithm>
#include <iostream>
#include <mutex>
#include <vector>

static bool waitFor(const std::function<bool()>& condition, int timeout = 15000) {
    QElapsedTimer timer; timer.start();
    while (!condition() && timer.elapsed() < timeout) {
        QCoreApplication::processEvents(QEventLoop::AllEvents, 20);
        QThread::msleep(10);
    }
    return condition();
}
static QString body(MeetingController& controller, int row) {
    return controller.messages()->data(controller.messages()->index(row), ChatModel::BodyRole).toString();
}
struct Events final : livekit::core::RoomEventInterface {
    void OnConnected() override {}
    void OnChatMessageReceived(const livekit::core::ChatMessage& message) override {
        std::lock_guard lock(mutex); messages.push_back(message.message);
    }
    void OnTextReceived(const livekit::core::TextReceivedEvent& message) override {
        if (message.topic != "lk.chat") return;
        std::lock_guard lock(mutex); messages.push_back(message.text);
    }
    bool received(const std::string& text) {
        std::lock_guard lock(mutex);
        return std::find(messages.begin(), messages.end(), text) != messages.end();
    }
    std::mutex mutex;
    std::vector<std::string> messages;
};
int main(int argc, char* argv[]) {
    QCoreApplication app(argc, argv);
    const auto url = qEnvironmentVariable("MEET_TEST_URL");
    const auto tokenA = qEnvironmentVariable("MEET_TEST_TOKEN_A");
    const auto tokenB = qEnvironmentVariable("MEET_TEST_TOKEN_B");
    if (url.isEmpty() || tokenA.isEmpty() || tokenB.isEmpty()) return 77;
    MeetingController a, b;
    a.setAudioPlaybackEnabled(false); b.setAudioPlaybackEnabled(false);
    a.join(url, tokenA); b.join(url, tokenB);
    if (!waitFor([&] { return a.canSendChat() && b.canSendChat() &&
        a.participants()->rowCount() == 2 && b.participants()->rowCount() == 2; })) return 1;
    const auto hello = QString::fromUtf8(u8"Hello \u4f60\u597d \U0001f642\n<img src=x>");
    if (!a.sendChatMessage(hello)) return 2;
    if (!waitFor([&] { return !a.chatSending() && a.messages()->count() == 1 && b.messages()->count() == 1; })) {
        std::cerr << "Two-client chat delivery failed\n"; return 3;
    }
    if (body(a, 0) != hello || body(b, 0) != hello || b.unreadMessages() != 1 ||
        !a.messages()->data(a.messages()->index(0), ChatModel::IsLocalRole).toBool() ||
        b.messages()->data(b.messages()->index(0), ChatModel::SenderNameRole) != "Token A") return 4;
    b.setChatOpen(true);
    if (b.unreadMessages() != 0 || !b.sendChatMessage("reply")) return 5;
    if (!waitFor([&] { return a.messages()->count() == 2 && b.messages()->count() == 2 && !b.chatSending(); })) return 6;
    if (a.unreadMessages() != 1 || b.unreadMessages() != 0) return 7;
    if (a.sendChatMessage("   ") || a.sendChatMessage(QString(ChatModel::MaxMessageBytes + 1, 'x')) || a.chatSending()) return 8;
    const auto readOnlyToken = qEnvironmentVariable("MEET_TEST_TOKEN_C");
    if (!readOnlyToken.isEmpty()) {
        MeetingController observer;
        observer.setAudioPlaybackEnabled(false);
        observer.join(url, readOnlyToken);
        if (!waitFor([&] { return observer.connectionState() == "connected" && observer.participants()->rowCount() == 3; })) return 9;
        if (observer.canSendChat() || observer.sendChatMessage("forbidden") || observer.errorMessage().isEmpty()) return 10;
        if (!a.sendChatMessage("broadcast")) return 11;
        if (!waitFor([&] { return observer.messages()->count() == 1 && b.messages()->count() == 3; })) return 12;
    }
    a.leave(); b.leave();
    if (!waitFor([&] { return a.connectionState() == "disconnected" && b.connectionState() == "disconnected"; }) ||
        a.messages()->count() || b.messages()->count() || a.chatOpen() || b.chatOpen() || a.unreadMessages()) return 13;
    struct Runtime { Runtime() { livekit::core::Init(); } ~Runtime() { livekit::core::Destroy(); } } runtime;
    Events events;
    auto peer = livekit::core::CreateRoomUnique();
    peer->AddEventListener(&events);
    struct Cleanup {
        livekit::core::RoomInterface& room;
        ~Cleanup() { room.RemoveEventListener(); room.Disconnect(); }
    } cleanup{*peer};
    auto endpoint = url; endpoint.replace("ws://", "http://"); endpoint.replace("wss://", "https://");
    while (endpoint.endsWith('/')) endpoint.chop(1);
    if (!endpoint.endsWith("/rtc")) endpoint += "/rtc";
    auto options = livekit::core::default_room_connect_options(); options.auto_subscribe = false;
    b.join(url, tokenB);
    if (!peer->Connect(endpoint.toStdString(), tokenA.toStdString(), options) ||
        !waitFor([&] { return peer->IsConnected() && b.canSendChat() && b.participants()->rowCount() == 2; })) return 14;
    if (b.messages()->count() != 0 || !b.sendChatMessage("to SDK")) return 15;
    if (!waitFor([&] { return events.received("to SDK"); })) return 16;
    const auto sent = peer->GetLocalParticipant()->SendChatMessage("from SDK");
    if (!sent || !waitFor([&] { return b.messages()->count() == 2; })) return 17;
    if (!peer->GetLocalParticipant()->EditChatMessage("edited", *sent) ||
        !waitFor([&] { return body(b, 1) == "edited"; }) || b.messages()->count() != 2) return 18;
    auto removed = *sent; removed.deleted = true;
    QThread::msleep(2); // SDK edit timestamps have millisecond resolution.
    if (!peer->GetLocalParticipant()->EditChatMessage("", removed) || !waitFor([&] {
        return b.messages()->data(b.messages()->index(1), ChatModel::DeletedRole).toBool(); })) return 19;
    livekit::core::TextSendOptions textOptions; textOptions.topic = "lk.chat";
    if (!peer->GetLocalParticipant()->SendText("text stream chat", textOptions) ||
        !waitFor([&] { return b.messages()->count() == 3; }) || body(b, 2) != "text stream chat") return 20;
    textOptions.topic = "other-topic";
    if (!peer->GetLocalParticipant()->SendText("not a chat message", textOptions)) return 21;
    QElapsedTimer settle; settle.start();
    waitFor([&] { return settle.elapsed() >= 200; }, 1000);
    if (b.messages()->count() != 3) return 22;
    b.leave();
    if (!waitFor([&] { return b.connectionState() == "disconnected"; }) || b.messages()->count() || b.unreadMessages()) return 23;
    std::cout << "Chat delivery, UTF-8, permissions, unread counts, SDK edits/deletion, text streams and cleanup passed\n";
    return 0;
}
