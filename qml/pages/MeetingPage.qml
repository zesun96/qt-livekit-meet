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
            textFormat: Text.PlainText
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
        textFormat: Text.PlainText
        color: "#ffaaa4"
        wrapMode: Text.WordWrap
        Accessible.role: Accessible.AlertMessage
    }

    RowLayout {
        Layout.fillWidth: true
        Layout.fillHeight: true
        spacing: 16
        ColumnLayout {
            Layout.fillWidth: true
            Layout.fillHeight: true
            spacing: 12
            Rectangle {
                Layout.fillWidth: true
                Layout.fillHeight: true
                Layout.minimumHeight: 160
                visible: page.controller.activeScreenTrack.length > 0
                color: "#1b232d"
                radius: 16
                VideoView {
                    objectName: "screenVideo"
                    anchors.fill: parent
                    anchors.margins: 3
                    frames: page.controller.videoFrames
                    track: page.controller.activeScreenTrack
                }
                Label {
                    anchors.left: parent.left
                    anchors.top: parent.top
                    anchors.margins: 12
                    text: qsTr("Shared by %1").arg(page.controller.activePresenter)
                    textFormat: Text.PlainText
                    padding: 6
                    background: Rectangle { color: "#bb101419"; radius: 6 }
                }
                ComboBox {
                    anchors.right: parent.right
                    anchors.top: parent.top
                    anchors.margins: 12
                    width: Math.min(220, parent.width * 0.4)
                    visible: page.controller.screenShares.length > 1
                    model: page.controller.screenShares
                    textRole: "name"
                    valueRole: "track"
                    currentIndex: {
                        const shares = page.controller.screenShares
                        for (let i = 0; i < shares.length; ++i) {
                            if (shares[i].track === page.controller.activeScreenTrack) return i
                        }
                        return -1
                    }
                    onActivated: page.controller.selectScreenShare(currentValue)
                }
            }
            ScrollView {
                id: participantScroll
                Layout.fillWidth: true
                Layout.fillHeight: page.controller.activeScreenTrack.length === 0
                Layout.preferredHeight: page.controller.activeScreenTrack.length > 0 ? 120 : -1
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
                            Layout.minimumHeight: page.controller.activeScreenTrack.length > 0 ? 100 : 200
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

        }
        ChatPanel {
            visible: page.controller.chatOpen
            Layout.preferredWidth: Math.min(340, page.width * 0.46)
            Layout.fillHeight: true
            controller: page.controller
        }
    }

    Flow {
        Layout.fillWidth: true
        spacing: 8
        Button {
            text: page.controller.microphoneEnabled ? qsTr("Mute") : qsTr("Microphone")
            highlighted: page.controller.microphoneEnabled
            enabled: page.mediaReady && (page.controller.canPublishMicrophone || page.controller.microphoneEnabled)
            onClicked: page.controller.setMicrophoneEnabled(!page.controller.microphoneEnabled)
        }
        Button {
            text: page.controller.cameraEnabled ? qsTr("Camera off") : qsTr("Camera")
            highlighted: page.controller.cameraEnabled
            enabled: page.mediaReady && (page.controller.canPublishCamera || page.controller.cameraEnabled)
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
        Button {
            text: page.controller.screenSharing ? qsTr("Stop sharing") : qsTr("Share screen")
            highlighted: page.controller.screenSharing
            enabled: page.mediaReady && (page.controller.canPublishScreen || page.controller.screenSharing)
            onClicked: {
                if (page.controller.screenSharing) page.controller.stopScreenShare()
                else screenDialog.open()
            }
        }
        Button {
            objectName: "chatButton"
            text: qsTr("Chat") + (page.controller.unreadMessages > 0 ? " (" + page.controller.unreadMessages + ")" : "")
            highlighted: page.controller.chatOpen
            onClicked: page.controller.setChatOpen(!page.controller.chatOpen)
        }
        Button {
            text: page.controller.inPreview ? qsTr("Exit preview") : qsTr("Leave meeting")
            enabled: page.controller.connectionState !== "disconnecting"
            onClicked: page.controller.leave()
        }
    }

    ScreenSourceDialog {
        id: screenDialog
        controller: page.controller
        anchors.centerIn: parent
        width: Math.min(560, page.width)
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
