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
        RoomStatistics { controller: page.controller }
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
                            required property string identity
                            required property string participantSid
                            required property int connectionQuality
                            required property var rtcTracks
                            Layout.fillWidth: true
                            Layout.fillHeight: true
                            Layout.minimumHeight: page.controller.activeScreenTrack.length > 0 ? 100 : 200
                            participantName: displayName
                            localParticipant: isLocal
                            participantSpeaking: speaking
                            microphoneOn: microphoneEnabled
                            videoTrack: videoTrackId
                            frames: page.controller.videoFrames
                            participantIdentity: identity
                            participantSessionId: participantSid
                            quality: connectionQuality
                            statistics: rtcTracks
                            reconnecting: page.controller.connectionState === "reconnecting"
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

    MeetingToolbar {
        Layout.fillWidth: true
        controller: page.controller
        onShareRequested: screenDialog.open()
    }

    ScreenSourceDialog {
        id: screenDialog
        controller: page.controller
        anchors.centerIn: parent
        width: Math.min(680, page.width)
    }
}
