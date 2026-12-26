#include "meeting/MeetingController.h"
#include "meeting/DeviceRouting.h"
#include "meeting/RtcStatistics.h"

#include <QCoreApplication>
#include <iostream>

int main(int argc, char* argv[]) {
    QCoreApplication app(argc, argv);
    MeetingController controller;
    int failures = 0;
    const auto check = [&](bool condition, const char* message) {
        if (!condition) {
            std::cerr << message << '\n';
            ++failures;
        }
    };

    check(!controller.inPreview() && controller.participants()->rowCount() == 0,
          "Initial state must have no participants");
    check(controller.roomStatistics().isEmpty(), "Offline rooms must have no invented statistics");
    const QVariantList devices{QVariantMap{{"id", ""}}, QVariantMap{{"id", "usb"}},
                               QVariantMap{{"id", "built-in"}, {"default", true}}};
    check(deviceRoute(devices, {}).target == "built-in" && deviceRoute(devices, "usb").target == "usb",
          "System defaults must follow the OS and pinned inputs must stay pinned");
    check(deviceRoute(devices, "removed").lostSelection && deviceRoute({}, "usb").target.isEmpty(),
          "Disconnected inputs must be detected even when the final device disappears");
    ParticipantModel speakers;
    speakers.synchronize({{"me", "Me", true}, {"a", "A", false, true}, {"b", "B"}});
    check(speakers.speakerIndex() == 1, "Speaker view should follow active speech");
    speakers.synchronize({{"me", "Me", true}, {"a", "A"}, {"b", "B", false, true}});
    check(speakers.speakerIndex() == 2, "Speaker view should switch on new speech");
    speakers.synchronize({{"a", "A"}, {"b", "B"}});
    check(speakers.speakerIndex() == 1, "Silence and row removals should preserve speaker identity");
    speakers.clear();
    check(speakers.speakerIndex() == -1, "Leaving must reset the active speaker");
    CameraModes modes;
    modes.add({640, 480, 15});
    modes.add({1280, 720, 10});
    modes.add({1280, 720, 30});
    modes.add({1280, 720, 30});
    modes.add({0, 0, 60});
    check(modes.choices().size() == 2 && modes.choices("1280x720").size() == 2 &&
          modes.choices("640x480").size() == 1 && modes.preferred() == CameraSetting{},
          "Resolution choices must only offer supported rates and prefer 720p30");
    check(modes.preferred({640, 480, 30}).fps == 15, "Resolution changes must select a valid rate");
    RtcStatistics statistics;
    statistics.beginSample();
    check(!statistics.sample("track", "rtp", {1000, 100, 10, 1}, true).bitrateBps,
          "The first sample cannot establish a bitrate");
    statistics.endSample();
    statistics.beginSample();
    const auto measured = statistics.sample("track", "rtp", {2000, 1100, 100, 11}, true);
    check(measured.bitrateBps == 8000.0 && measured.lossPercent == 10.0,
          "Bitrate and receive loss must use counter deltas, including lost packets in the denominator");
    check(!statistics.sample("other-track", "rtp", {2000, 5000, 100, 0}, true).bitrateBps,
          "Identical RTP IDs on different tracks must have independent baselines");
    check(!statistics.sample("track", "rtp", {2000, 1200, 110, 11}, true).bitrateBps,
          "Repeated timestamps must not divide by zero or establish a new baseline");
    statistics.endSample();
    statistics.beginSample();
    check(statistics.sample("track", "rtp", {3000, 1100, 100, 11}, true).bitrateBps == 0.0,
          "Zero traffic must be distinct from missing statistics");
    check(!statistics.sample("track", "rtp", {4000, 50, 5, 0}, true).bitrateBps,
          "Counter resets must invalidate the interval");
    check(!statistics.sample("track", "rtp", {5000, 150, 15, 1}, false).lossPercent,
          "Sender loss must remain unavailable when the SDK has no remote loss count");
    statistics.endSample();
    statistics.beginSample();
    statistics.endSample();
    statistics.beginSample();
    check(!statistics.sample("track", "rtp", {6000, 250, 25, 1}, true).bitrateBps,
          "Removed and recreated streams must start with a fresh baseline");
    statistics.reset();
    check(!statistics.sample("track", "rtp", {7000, 350, 35, 1}, true).bitrateBps,
          "Session teardown must clear statistics history");
    controller.preview("Test", "   ");
    check(!controller.inPreview() && !controller.errorMessage().isEmpty(),
          "Blank names must not enter preview");

    for (int cycle = 0; cycle < 3; ++cycle) {
        controller.preview(" Test room ", " Alice ");
        check(controller.inPreview() && controller.roomName() == "Test room",
              "Preview must trim the room name");
        auto* model = controller.participants();
        check(model->rowCount() == 1 && controller.errorMessage().isEmpty(),
              "Preview must contain exactly one participant and clear errors");
        check(model->data(model->index(0), ParticipantModel::DisplayNameRole) == "Alice",
              "Participant name must be trimmed");
        check(model->data(model->index(0), ParticipantModel::IsLocalRole).toBool(),
              "Preview participant must be local");
        check(model->rowCount(model->index(0)) == 0,
              "List entries must not have children");
        controller.leave();
        check(!controller.inPreview() && model->rowCount() == 0 && controller.roomName().isEmpty(),
              "Leaving must clear preview state and participants");
    }

    controller.join("invalid", "test-token");
    check(!controller.errorMessage().isEmpty(), "Invalid endpoints must be rejected");
    controller.join("http://127.0.0.1:7880/rtc", "");
    check(!controller.errorMessage().isEmpty(), "Empty tokens must be rejected");
    controller.join("http://127.0.0.1:7880/rtc?access_token=hidden", "test-token-never-sent");
    check(!controller.meetingVisible() && !controller.errorMessage().isEmpty(),
          "Credentials in URL queries must be rejected");
    if (!controller.livekitAvailable()) {
        controller.join("http://127.0.0.1:7880/rtc", "test-token-never-sent");
        check(!controller.meetingVisible() && controller.connectionState() == "failed" &&
              !controller.errorMessage().isEmpty(), "SDK-disabled builds must report an explicit error");
        controller.preview("After failure", "Alice");
        controller.leave();
        check(!controller.meetingVisible() && controller.connectionState() == "disconnected",
              "Preview after a failed join must leave immediately without a live-room transition");
    }
    controller.clearError();
    check(controller.errorMessage().isEmpty(), "Error must be clearable");

    ParticipantModel model;
    int updates = 0;
    QObject::connect(&model, &QAbstractItemModel::dataChanged, &app, [&] { ++updates; });
    model.synchronize({{"alice", "Alice", true}, {"bob", "Bob", false}});
    check(model.rowCount() == 2, "Snapshot must include local and remote participants");
    model.synchronize({{"bob", "Robert", false, true}, {"alice", "Alice", true}});
    check(model.data(model.index(0), ParticipantModel::IdentityRole) == "alice" && updates == 1,
          "Reordered snapshots must retain rows and update changed participants once");
    check(model.data(model.index(1), ParticipantModel::DisplayNameRole) == "Robert" &&
          model.data(model.index(1), ParticipantModel::SpeakingRole).toBool(),
          "Name and speaking updates must reach the model");
    model.synchronize({{"bob", "", false}, {"bob", "Duplicate", false}, {"", "Invalid", false}});
    check(model.rowCount() == 1 && model.data(model.index(0), ParticipantModel::DisplayNameRole) == "bob",
          "Departures, duplicate identities and missing names must be handled");
    model.clear();
    MeetingParticipant diagnostic{"diagnostic", "Stats", false};
    diagnostic.sid = "PA_demo";
    diagnostic.connectionQuality = 3;
    diagnostic.rtcTracks = {QVariantMap{{"sid", "TR_demo"}, {"status", "Subscribed"}}};
    model.synchronize({diagnostic});
    check(model.data(model.index(0), ParticipantModel::SidRole) == "PA_demo" &&
          model.data(model.index(0), ParticipantModel::ConnectionQualityRole) == 3 &&
          model.data(model.index(0), ParticipantModel::RtcTracksRole).toList() == diagnostic.rtcTracks,
          "Participant diagnostics must reach QML roles");
    model.clear();
    check(model.rowCount() == 0 && !model.data(model.index(2), ParticipantModel::DisplayNameRole).isValid(),
          "Cleared models and invalid indexes must be safe");
    check(!controller.microphoneEnabled() && !controller.cameraEnabled(),
          "Capture devices must remain closed until explicitly enabled in a connected room");
    controller.setMicrophoneEnabled(true);
    controller.setCameraEnabled(true);
    check(!controller.microphoneEnabled() && !controller.cameraEnabled() && !controller.mediaBusy(),
          "Offline preview and disconnected controls must not start capture");
    controller.requestScreenPreviews({"monitor:offline-test"});
    check(controller.screenPreviewStates().isEmpty() && !controller.screenPreviewFrames()->get("monitor:offline-test"),
          "Offline UI preview must never start desktop capture");

    const unsigned char bgra[]{10, 20, 30, 0, 0, 0, 0, 0, 40, 50, 60, 0};
    const auto pixels = convertBgra(bgra, 1, 2, 8, 90);
    check(pixels.width == 1 && pixels.height == 2 && pixels.rotation == 90 &&
          static_cast<unsigned char>(pixels.rgba[0]) == 30 &&
          static_cast<unsigned char>(pixels.rgba[4]) == 60 &&
          static_cast<unsigned char>(pixels.rgba[3]) == 255,
          "BGRA conversion must preserve padded rows, color channels and rotation");
    check(convertBgra(bgra, 2, 2, 8).rgba.isEmpty() &&
          convertBgra(bgra, 1, 2, 3).rgba.isEmpty() &&
          convertBgra(bgra, 1, 2, 8, 45).rgba.isEmpty(),
          "Malformed video layouts must be rejected");
    const auto smallThumbnail = thumbnailBgra(bgra, 1, 2, 8);
    check(smallThumbnail.width == 1 && smallThumbnail.height == 2 &&
          smallThumbnail.rgba == convertBgra(bgra, 1, 2, 8).rgba,
          "Small previews must retain color channels and padded rows without upscaling");
    QByteArray desktop(3840 * 2160 * 4, char(80));
    const auto thumbnail = thumbnailBgra({reinterpret_cast<const unsigned char*>(desktop.constData()), size_t(desktop.size())},
                                        3840, 2160, 3840 * 4);
    check(thumbnail.width == 320 && thumbnail.height == 180 && thumbnail.rgba.size() == 320 * 180 * 4 &&
          static_cast<unsigned char>(thumbnail.rgba[0]) == 80 && static_cast<unsigned char>(thumbnail.rgba[3]) == 255,
          "Desktop previews must be bounded to 320x180 with opaque RGBA output");
    check(thumbnailBgra(bgra, 1, 2, 3).rgba.isEmpty() && thumbnailBgra(bgra, 32769, 1, 131076).rgba.isEmpty(),
          "Invalid preview dimensions and strides must be rejected");
    const unsigned char red[]{82, 82, 82, 82, 90, 240};
    const auto decoded = convertI420(red, 2, 2, {{{0, 2}, {4, 1}, {5, 1}}});
    check(decoded.rgba.size() == 16 && static_cast<unsigned char>(decoded.rgba[0]) > 250 &&
          static_cast<unsigned char>(decoded.rgba[1]) < 5 &&
          static_cast<unsigned char>(decoded.rgba[2]) < 5,
          "I420 conversion must reconstruct video colors");
    check(convertI420(red, 3, 3, {{{0, 3}, {4, 2}, {5, 2}}}).rgba.isEmpty() &&
          convertI420(red, 2, 2, {{{0, 2}, {4, size_t(-1)}, {6, 1}}}).rgba.isEmpty(),
          "Invalid planes and overflowing strides must be safe");
    VideoFrames frames;
    frames.put("video", decoded);
    const auto held = frames.get("video");
    frames.put("video", pixels);
    check(held && held->width == 2 && frames.get("video")->width == 1,
          "Latest-frame replacement must preserve frames already held by the renderer");
    frames.remove("video");
    check(!frames.get("video") && held->rgba.size() == 16, "Track removal must release only stored frames");
    ChatModel chat;
    MeetingChatMessage first{"id", "alice", "Alice", "<b>Plain text</b>", 1000};
    check(chat.upsert(first) == ChatModel::Change::Added && chat.rowCount() == 1,
          "New chat messages must be appended");
    check(chat.upsert(first) == ChatModel::Change::Ignored && chat.rowCount() == 1,
          "Duplicate chat IDs from one sender must not append twice");
    auto edit = first;
    edit.body = "Edited"; edit.editTimestamp = 2000;
    check(chat.upsert(edit) == ChatModel::Change::Updated &&
          chat.data(chat.index(0), ChatModel::BodyRole) == "Edited", "Edits must update existing messages");
    edit.editTimestamp = 1500; edit.body = "Stale";
    check(chat.upsert(edit) == ChatModel::Change::Ignored,
          "Out-of-order edits must not overwrite newer content");
    edit.editTimestamp = 3000; edit.deleted = true;
    chat.upsert(edit);
    check(chat.data(chat.index(0), ChatModel::DeletedRole).toBool() &&
          chat.data(chat.index(0), ChatModel::BodyRole).toString().isEmpty(),
          "Deleted chat content must be removed");
    first.senderIdentity = "bob";
    check(chat.upsert(first) == ChatModel::Change::Added && chat.rowCount() == 2,
          "Different senders must not overwrite each other's message IDs");
    first.id = "oversized"; first.body = QString(ChatModel::MaxMessageBytes + 1, 'x');
    check(chat.upsert(first) == ChatModel::Change::Ignored, "Oversized received messages must be rejected");
    for (int i = 0; i < ChatModel::MaxMessages + 5; ++i) {
        chat.upsert({QString::number(i), "alice", {}, "message", 1000 + i});
    }
    check(chat.rowCount() == ChatModel::MaxMessages &&
          chat.data(chat.index(0), ChatModel::MessageIdRole) == "5", "Chat history must remain bounded");
    controller.messages()->upsert({"preview", "local", {}, "Preview message", 1000});
    controller.setChatOpen(true);
    check(!controller.sendChatMessage("offline") && !controller.chatSending(),
          "Offline chat must fail explicitly without faking a sent message");
    controller.leave();
    check(controller.messages()->rowCount() == 0 && !controller.chatOpen() && controller.unreadMessages() == 0,
          "Leaving must clear chat history and unread state");
    controller.participants()->synchronize({{"local", "Alice", true, false, false, false, {}, true, "local-screen"},
                                           {"remote", "Bob", false, false, false, false, {}, true, "remote-screen"}});
    controller.selectScreenShare("remote-screen");
    check(controller.screenShares().size() == 2 && controller.activeScreenTrack() == "remote-screen" &&
          controller.activePresenter() == "Bob", "Multiple shared screens must be selectable by track ID");
    controller.selectScreenShare("invalid-screen");
    check(controller.activeScreenTrack() == "remote-screen", "Invalid shared screen selection must be ignored");
    controller.leave();
    check(controller.activeScreenTrack().isEmpty() && controller.screenShares().isEmpty(),
          "Leaving must clear shared screen presentation state");
    return failures == 0 ? 0 : 1;
}
