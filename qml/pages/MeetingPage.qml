import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import Meet.Backend 1.0
import "../components"

ColumnLayout {
    id: page
    objectName: "meetingPage"
    required property MeetingController controller
    spacing: 24

    RowLayout {
        Layout.fillWidth: true
        Label {
            Layout.fillWidth: true
            text: page.controller.roomName
            font.pixelSize: 24
            elide: Text.ElideRight
        }
        Label { text: qsTr("UI preview"); color: "#72d6ba" }
    }

    GridLayout {
        Layout.fillWidth: true
        Layout.fillHeight: true
        columns: Math.max(1, Math.min(tiles.count, width > 1000 ? 3 : (width > 650 ? 2 : 1)))
        columnSpacing: 16
        rowSpacing: 16

        Repeater {
            id: tiles
            model: page.controller.participants
            delegate: ParticipantTile {
                required property string displayName
                required property bool isLocal
                Layout.fillWidth: true
                Layout.fillHeight: true
                Layout.minimumHeight: 200
                participantName: displayName
                localParticipant: isLocal
            }
        }
    }

    RowLayout {
        Layout.alignment: Qt.AlignHCenter
        spacing: 12
        Button { text: qsTr("Microphone"); enabled: false }
        Button { text: qsTr("Camera"); enabled: false }
        Button { text: qsTr("Share screen"); enabled: false }
        Button {
            text: qsTr("Exit preview")
            onClicked: page.controller.leave()
        }
    }
}
