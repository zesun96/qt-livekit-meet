#include "meeting/MeetingController.h"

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
    check(model.rowCount() == 0 && !model.data(model.index(2), ParticipantModel::DisplayNameRole).isValid(),
          "Cleared models and invalid indexes must be safe");
    check(!controller.microphoneEnabled() && !controller.cameraEnabled(),
          "Capture devices must remain closed until explicitly enabled in a connected room");
    controller.setMicrophoneEnabled(true);
    controller.setCameraEnabled(true);
    check(!controller.microphoneEnabled() && !controller.cameraEnabled() && !controller.mediaBusy(),
          "Offline preview and disconnected controls must not start capture");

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
    return failures == 0 ? 0 : 1;
}
