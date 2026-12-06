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
            text: page.controller.roomName || qsTr("Meeting")
            font.pixelSize: 24
            elide: Text.ElideRight
        }
        BusyIndicator {
            running: ["connecting", "reconnecting", "disconnecting"].includes(page.controller.connectionState)
            visible: running
            Layout.preferredWidth: 28
            Layout.preferredHeight: 28
        }
        Label { text: page.controller.statusText; color: "#72d6ba" }
    }

    ScrollView {
        id: participantScroll
        Layout.fillWidth: true
        Layout.fillHeight: true
        contentWidth: availableWidth
        clip: true

        GridLayout {
            width: participantScroll.availableWidth
            height: Math.max(implicitHeight, participantScroll.availableHeight)
            columns: Math.max(1, Math.min(tiles.count, width > 1000 ? 3 : (width > 650 ? 2 : 1)))
            columnSpacing: 16
            rowSpacing: 16

            Repeater {
                id: tiles
                model: page.controller.participants
                delegate: ParticipantTile {
                    required property string displayName
                    required property bool isLocal
                    required property bool speaking
                    Layout.fillWidth: true
                    Layout.fillHeight: true
                    Layout.minimumHeight: 200
                    participantName: displayName
                    localParticipant: isLocal
                    participantSpeaking: speaking
                }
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
            text: page.controller.inPreview ? qsTr("Exit preview") : qsTr("Leave meeting")
            enabled: page.controller.connectionState !== "disconnecting"
            onClicked: page.controller.leave()
        }
    }
}
