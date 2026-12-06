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
    return failures == 0 ? 0 : 1;
}
