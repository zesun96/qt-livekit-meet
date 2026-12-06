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
    controller.join("http://127.0.0.1:7880/rtc", "test-token-never-sent");
    check(!controller.inPreview() && !controller.errorMessage().isEmpty(),
          "Unimplemented room integration must report an error instead of faking a connection");
    controller.clearError();
    check(controller.errorMessage().isEmpty(), "Error must be clearable");
    return failures == 0 ? 0 : 1;
}
