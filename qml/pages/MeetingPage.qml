import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import Meet.Backend 1.0
import "../components"

ColumnLayout {
    id: page
    objectName: "meetingPage"
    required property MeetingController controller
    spacing: 16
    property bool speakerView: false
    property int pageIndex: 0
    readonly property bool sharing: controller.activeScreenTrack.length > 0
    readonly property bool spotlight: speakerView && !sharing && tiles.count > 0
    readonly property int featured: spotlight ? controller.participants.speakerIndex : -1
    readonly property int remaining: tiles.count - (spotlight ? 1 : 0)
    readonly property int capacity: sharing || spotlight ? Math.max(1, Math.min(9, Math.floor(stage.width / 150))) : 81
    readonly property int pageCount: Math.max(1, Math.ceil(remaining / capacity))
    onPageCountChanged: pageIndex = Math.min(pageIndex, pageCount - 1)
    onSharingChanged: pageIndex = 0
    onSpeakerViewChanged: pageIndex = 0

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
        RowLayout {
            visible: page.pageCount > 1
            ToolButton {
                text: "‹"
                Accessible.name: qsTr("Previous page")
                enabled: page.pageIndex > 0
                onClicked: --page.pageIndex
            }
            Label { text: (page.pageIndex + 1) + " / " + page.pageCount }
            ToolButton {
                text: "›"
                Accessible.name: qsTr("Next page")
                enabled: page.pageIndex + 1 < page.pageCount
                onClicked: ++page.pageIndex
            }
        }
        Row {
            visible: !page.sharing
            spacing: 2
            Repeater {
                model: [qsTr("Grid"), qsTr("Speaker")]
                delegate: Button {
                    required property int index
                    required property string modelData
                    objectName: index === 0 ? "gridLayoutButton" : "speakerLayoutButton"
                    text: modelData
                    highlighted: page.speakerView === (index === 1)
                    onClicked: page.speakerView = index === 1
                }
            }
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
            Item {
                id: stage
                objectName: "participantStage"
                Layout.fillWidth: true
                Layout.fillHeight: !page.sharing
                Layout.preferredHeight: page.sharing ? 112 : 300
                clip: true
                readonly property int shown: Math.min(page.capacity, page.remaining - page.pageIndex * page.capacity)
                readonly property int columns: Math.max(1, page.sharing || page.spotlight
                    ? shown : Math.min(9, Math.ceil(Math.sqrt(shown))))
                readonly property int rows: Math.max(1, Math.ceil(shown / columns))
                readonly property int gap: shown > 16 ? 4 : 10
                readonly property real mainHeight: page.spotlight && shown > 0
                    ? height - Math.min(120, height * 0.28) - gap : height
                readonly property real offset: page.spotlight ? mainHeight + gap : 0
                readonly property real cellWidth: Math.max(0, (width + gap) / columns - gap)
                readonly property real cellHeight: Math.max(0, (height - offset + gap) / rows - gap)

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
                        required property int index
                        readonly property bool primary: page.featured === index
                        readonly property int slot: index - (page.featured >= 0 && index > page.featured ? 1 : 0)
                                                    - page.pageIndex * page.capacity
                        visible: primary || (slot >= 0 && slot < stage.shown)
                        x: primary ? 0 : (slot % stage.columns) * (stage.cellWidth + stage.gap)
                        y: primary ? 0 : stage.offset + Math.floor(slot / stage.columns) * (stage.cellHeight + stage.gap)
                        width: primary ? stage.width : stage.cellWidth
                        height: primary ? stage.mainHeight : stage.cellHeight
                        participantName: displayName
                        localParticipant: isLocal
                        participantSpeaking: speaking
                        microphoneOn: microphoneEnabled
                        videoTrack: visible ? videoTrackId : ""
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
