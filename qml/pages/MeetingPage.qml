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
    readonly property bool mediaReady: controller.connectionState === "connected" && !controller.mediaBusy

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

    Label {
        Layout.fillWidth: true
        visible: text.length > 0
        text: page.controller.errorMessage
        color: "#ffaaa4"
        wrapMode: Text.WordWrap
        Accessible.role: Accessible.AlertMessage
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
                    required property bool microphoneEnabled
                    required property string videoTrackId
                    Layout.fillWidth: true
                    Layout.fillHeight: true
                    Layout.minimumHeight: 200
                    participantName: displayName
                    localParticipant: isLocal
                    participantSpeaking: speaking
                    microphoneOn: microphoneEnabled
                    videoTrack: videoTrackId
                    frames: page.controller.videoFrames
                }
            }
        }
    }

    RowLayout {
        Layout.alignment: Qt.AlignHCenter
        spacing: 12
        Button {
            text: page.controller.microphoneEnabled ? qsTr("Mute") : qsTr("Microphone")
            highlighted: page.controller.microphoneEnabled
            enabled: page.mediaReady && page.controller.canPublishMicrophone
            onClicked: page.controller.setMicrophoneEnabled(!page.controller.microphoneEnabled)
        }
        Button {
            text: page.controller.cameraEnabled ? qsTr("Camera off") : qsTr("Camera")
            highlighted: page.controller.cameraEnabled
            enabled: page.mediaReady && page.controller.canPublishCamera
            onClicked: page.controller.setCameraEnabled(!page.controller.cameraEnabled)
        }
        Button {
            text: page.controller.audioPlaybackEnabled ? qsTr("Speaker on") : qsTr("Speaker off")
            enabled: page.mediaReady
            onClicked: page.controller.setAudioPlaybackEnabled(!page.controller.audioPlaybackEnabled)
        }
        Button {
            text: qsTr("Devices")
            enabled: page.mediaReady
            onClicked: deviceDialog.open()
        }
        Button { text: qsTr("Share screen"); enabled: false }
        Button {
            text: page.controller.inPreview ? qsTr("Exit preview") : qsTr("Leave meeting")
            enabled: page.controller.connectionState !== "disconnecting"
            onClicked: page.controller.leave()
        }
    }

    Dialog {
        id: deviceDialog
        title: qsTr("Devices")
        anchors.centerIn: parent
        width: Math.min(480, page.width)
        modal: true
        standardButtons: Dialog.Close
        function selectedIndex(devices, id) {
            for (let i = 0; i < devices.length; ++i) {
                if (devices[i].id === id) return i
            }
            return -1
        }
        contentItem: ColumnLayout {
            spacing: 12
            Label { text: qsTr("Microphone") }
            ComboBox {
                Layout.fillWidth: true
                model: page.controller.audioInputs
                textRole: "label"
                valueRole: "id"
                currentIndex: deviceDialog.selectedIndex(model, page.controller.audioInputDevice)
                enabled: page.mediaReady
                onActivated: page.controller.selectDevice("input", currentValue)
            }
            Label { text: qsTr("Speaker") }
            ComboBox {
                Layout.fillWidth: true
                model: page.controller.audioOutputs
                textRole: "label"
                valueRole: "id"
                currentIndex: deviceDialog.selectedIndex(model, page.controller.audioOutputDevice)
                enabled: page.mediaReady
                onActivated: page.controller.selectDevice("output", currentValue)
            }
            Label { text: qsTr("Camera") }
            ComboBox {
                Layout.fillWidth: true
                model: page.controller.cameras
                textRole: "label"
                valueRole: "id"
                currentIndex: deviceDialog.selectedIndex(model, page.controller.cameraDevice)
                enabled: page.mediaReady
                onActivated: page.controller.selectDevice("camera", currentValue)
            }
            Button {
                text: qsTr("Refresh")
                enabled: page.mediaReady
                onClicked: page.controller.refreshDevices()
            }
        }
    }
}
