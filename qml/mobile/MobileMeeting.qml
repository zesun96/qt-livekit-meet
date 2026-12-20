import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import Meet.Backend 1.0
import "../components"

Item {
    id: page
    objectName: "mobileMeeting"
    required property MeetingController controller
    readonly property bool wide: width > height
    readonly property bool connected: controller.connectionState === "connected"
    readonly property bool ready: connected && !controller.mediaBusy && !mobileActions.busy
    readonly property bool presenting: controller.activeScreenTrack.length > 0
    property string pinned: ""
    property bool speakerView: false
    readonly property bool focused: presenting || pinned.length > 0 || speakerView
    function choose(id) {
        if (presenting) return
        speakerView = false
        pinned = pinned === id || participants.count < 2 ? "" : id
    }
    function resetFocus() {
        pinned = ""
        speakerView = false
    }
    function activeIndex() {
        let remote = -1
        for (let i = 0; i < participants.count; ++i) {
            const tile = participants.itemAt(i)
            if (!tile) continue
            if (tile.identity === pinned) return i
            if (!tile.local) {
                if (remote < 0) remote = i
                if (speakerView && tile.talking) return i
            }
        }
        return Math.max(0, remote)
    }
    ColumnLayout {
        anchors.fill: parent
        anchors.margins: page.wide ? 8 : 14
        spacing: page.wide ? 6 : 12
        RowLayout {
            Layout.fillWidth: true
            spacing: 6
            Rectangle {
                width: 9; height: 9; radius: 5
                color: page.connected ? "#72d6ba" : "#e9bc78"
            }
            ColumnLayout {
                Layout.fillWidth: true
                spacing: 1
                Label {
                    Layout.fillWidth: true
                    font.pixelSize: 19
                    font.weight: Font.DemiBold
                    text: page.controller.roomName || qsTr("Meeting")
                    textFormat: Text.PlainText
                    elide: Text.ElideRight
                }
                Label {
                    visible: !page.wide || !page.connected
                    font.pixelSize: 12
                    color: "#acbecb"
                    text: page.controller.inPreview ? qsTr("Offline preview") : page.controller.statusText
                }
            }
            AbstractButton {
                implicitWidth: 44; implicitHeight: 44
                visible: participants.count > 1 && !page.presenting
                Accessible.name: page.focused ? qsTr("Grid view") : qsTr("Speaker view")
                onClicked: if (page.focused) page.resetFocus(); else page.speakerView = true
                MeetingIcon { anchors.centerIn: parent; name: page.focused ? "grid" : "person" }
            }
            AbstractButton {
                implicitWidth: 68; implicitHeight: 44
                Accessible.name: qsTr("Participants")
                onClicked: roster.open()
                background: Rectangle { color: "#21303b"; radius: 14 }
                Row {
                    anchors.centerIn: parent
                    spacing: 7
                    MeetingIcon { name: "people"; width: 19; height: width }
                    Label { text: participants.count; font.weight: Font.Medium }
                }
            }
        }
        Label {
            Layout.fillWidth: true
            visible: text.length > 0
            text: mobileActions.error || page.controller.errorMessage
            color: "#ffaaa4"; textFormat: Text.PlainText
            wrapMode: Text.WordWrap
        }
        Flickable {
            id: stage
            Layout.fillWidth: true
            Layout.fillHeight: true
            clip: true
            contentWidth: width
            readonly property int columns: participants.count < 2 || (!page.wide && participants.count === 2) ? 1 : 2
            readonly property int rows: Math.max(1, Math.ceil(participants.count / columns))
            readonly property int gap: 9
            readonly property real cellW: (width - gap * (columns - 1)) / columns
            readonly property real cellH: (height - gap * (Math.min(rows, 2) - 1)) / Math.min(rows, 2)
            readonly property int current: page.focused ? page.activeIndex() : -1
            contentHeight: page.focused ? height : rows * (cellH + gap) - gap
            boundsBehavior: Flickable.StopAtBounds
            onCurrentChanged: contentY = 0
            VideoView {
                visible: page.presenting
                anchors.fill: parent
                frames: page.controller.videoFrames
                track: page.controller.activeScreenTrack
            }
            Label {
                anchors.centerIn: parent; color: "#acbecb"
                visible: participants.count === 0 && !page.presenting
                text: page.controller.statusText
            }
            Repeater {
                id: participants
                model: page.controller.participants
                onItemRemoved: (index, item) => {
                    if (detail.tile === item) detail.close()
                    if (item.identity === page.pinned) page.resetFocus()
                }
                delegate: PersonTile {
                    id: participant
                    required property int index
                    required property string displayName
                    required property bool isLocal
                    required property bool speaking
                    required property bool microphoneEnabled
                    required property string videoTrackId
                    required property int connectionQuality
                    readonly property bool pip: page.focused && local && (page.presenting || index !== stage.current)
                    visible: !page.focused || pip || (!page.presenting && index === stage.current)
                    width: pip ? Math.min(126, stage.width * 0.32) : page.focused ? stage.width : stage.cellW
                    height: pip ? Math.min(width * 1.24, stage.height * 0.37) : page.focused ? stage.height : stage.cellH
                    x: pip ? stage.width - width - 12 : page.focused ? 0 : (index % stage.columns) * (width + stage.gap)
                    y: pip ? stage.height - height - 12 : page.focused ? 0 : Math.floor(index / stage.columns) * (height + stage.gap)
                    z: pip ? 3 : 1
                    tint: index
                    local: isLocal
                    mic: microphoneEnabled
                    mirror: local && mobileActions.front
                    quality: connectionQuality
                    track: videoTrackId
                    title: displayName || identity
                    talking: speaking
                    frames: page.controller.videoFrames
                    onFocusRequested: if (page.focused) page.resetFocus(); else page.choose(identity)
                    onDetailsRequested: {
                        detail.tile = participant
                        detail.open()
                    }
                }
            }
        }
        RowLayout {
            Layout.fillWidth: true
            Layout.maximumWidth: 520
            Layout.alignment: Qt.AlignHCenter
            spacing: 0
            CallControl {
                Layout.fillWidth: true
                compact: page.wide
                caption: qsTr("Mic")
                glyph: selected ? "microphone" : "microphone-off"
                selected: page.controller.microphoneEnabled
                enabled: page.ready && (selected || page.controller.canPublishMicrophone)
                onClicked: mobileActions.toggleMicrophone()
            }
            CallControl {
                Layout.fillWidth: true
                compact: page.wide
                caption: qsTr("Camera")
                glyph: selected ? "camera" : "camera-off"
                selected: page.controller.cameraEnabled
                enabled: page.ready && (selected || page.controller.canPublishCamera)
                onClicked: mobileActions.toggleCamera()
            }
            CallControl {
                Layout.fillWidth: true
                compact: page.wide
                caption: qsTr("Flip")
                glyph: "flip"
                enabled: page.ready && page.controller.cameraEnabled && page.controller.cameras.length > 1
                onClicked: mobileActions.flipCamera()
            }
            CallControl {
                Layout.fillWidth: true
                compact: page.wide
                caption: qsTr("Audio")
                glyph: selected ? "speaker" : "mute"
                selected: !page.controller.inPreview && page.controller.audioPlaybackEnabled
                enabled: page.ready
                onClicked: page.controller.setAudioPlaybackEnabled(!selected)
            }
            CallControl {
                Layout.fillWidth: true
                compact: page.wide
                caption: qsTr("Chat")
                glyph: "chat"
                selected: page.controller.chatOpen
                onClicked: page.controller.setChatOpen(true)
                Rectangle {
                    visible: page.controller.unreadMessages > 0
                    anchors.right: parent.right
                    width: 11; height: 11; radius: 6; color: "#72d6ba"
                }
            }
            CallControl {
                Layout.fillWidth: true
                compact: page.wide
                caption: qsTr("Leave")
                glyph: "leave"
                destructive: true
                onClicked: page.controller.leave()
            }
        }
    }
    ParticipantStatisticsDialog {
        id: detail
        property PersonTile tile: null
        participantName: tile ? tile.title : ""
        identity: tile ? tile.identity : ""
        sid: tile ? tile.participantSid : ""
        localParticipant: tile ? tile.local : false
        reconnecting: page.controller.connectionState === "reconnecting"
        quality: tile && !reconnecting ? tile.quality : -1
        tracks: tile ? tile.rtcTracks : []
        onClosed: tile = null
    }
    Popup {
        id: roster
        parent: Overlay.overlay
        anchors.centerIn: parent
        modal: true
        width: Math.min(page.width - 30, 400)
        height: Math.min(page.height - 40, 110 + participants.count * 54)
        background: Rectangle { color: "#202c36"; radius: 22 }
        contentItem: ColumnLayout {
            RowLayout {
                Label { text: qsTr("Participants"); Layout.fillWidth: true; font.pixelSize: 19 }
                ToolButton { text: qsTr("Close"); onClicked: roster.close() }
            }
            ListView {
                Layout.fillWidth: true
                Layout.fillHeight: true
                clip: true
                model: page.controller.participants
                delegate: ItemDelegate {
                    required property string displayName
                    required property string identity
                    required property bool isLocal
                    width: ListView.view.width
                    height: 52
                    text: isLocal ? qsTr("You") : displayName || identity
                    contentItem: Label { text: parent.text; textFormat: Text.PlainText; elide: Text.ElideRight }
                    onClicked: { page.choose(identity); roster.close() }
                }
            }
        }
    }
    Popup {
        id: chat
        parent: Overlay.overlay
        anchors.centerIn: parent
        width: Math.min(page.width - 20, 480)
        height: page.height - 20
        modal: true
        padding: 0
        visible: page.controller.chatOpen
        onClosed: { page.controller.setChatOpen(false); Qt.inputMethod.hide() }
        contentItem: ChatPanel { controller: page.controller }
    }
}
