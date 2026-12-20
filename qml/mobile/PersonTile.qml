import QtQuick
import QtQuick.Controls
import Meet.Backend 1.0
import "../components"

Rectangle {
    id: tile
    objectName: "mobileParticipant"
    required property string identity
    required property string participantSid
    required property var rtcTracks
    required property string title
    required property string track
    required property bool local
    required property bool mic
    required property bool talking
    required property bool mirror
    required property int quality
    required property int tint
    required property VideoFrames frames
    signal focusRequested()
    signal detailsRequested()
    radius: 18
    readonly property bool tiny: width < 134 || height < 142
    readonly property color accent: ["#82e1c6", "#9abaff", "#f2bb92", "#d3adf1"][Math.max(tint, 0) % 4]
    gradient: Gradient {
        GradientStop { position: 0; color: Qt.tint("#16202a", Qt.alpha(tile.accent, 0.13)) }
        GradientStop { position: 1; color: "#15202a" }
    }
    Rectangle {
        anchors.centerIn: parent
        visible: !video.hasFrame
        width: Math.max(30, Math.min(112, tile.width * 0.46, tile.height * 0.4))
        height: width
        radius: width / 2
        color: Qt.alpha(tile.accent, 0.18)
        Label {
            anchors.centerIn: parent
            font.pixelSize: parent.width * 0.40
            font.weight: Font.DemiBold
            color: tile.accent
            text: tile.title.trim().split(/\s+/).slice(0, 2).map(word => word.charAt(0)).join("").toUpperCase()
            textFormat: Text.PlainText
        }
    }
    VideoView {
        id: video
        anchors.fill: parent
        anchors.margins: 3
        frames: tile.frames
        track: tile.track
        mirrored: tile.mirror
    }
    Rectangle {
        anchors.fill: parent
        radius: tile.radius
        color: "transparent"
        border.width: tile.talking ? 2 : 1
        border.color: tile.talking ? "#72d6ba" : "#19ffffff"
    }
    AbstractButton {
        anchors.fill: parent
        Accessible.name: qsTr("Focus %1").arg(tile.title)
        onClicked: tile.focusRequested()
    }
    AbstractButton {
        anchors.right: parent.right
        visible: !tile.tiny
        width: 46; height: 46
        Accessible.name: qsTr("Track statistics")
        onClicked: tile.detailsRequested()
        ConnectionQuality { anchors.centerIn: parent; quality: tile.quality; scale: 0.78 }
    }
    Rectangle {
        anchors.left: parent.left
        anchors.bottom: parent.bottom
        anchors.margins: 9
        width: Math.min(parent.width - 18, name.implicitWidth + 42)
        height: 26
        radius: 9
        color: "#ca101419"
        MeetingIcon {
            anchors.left: parent.left
            anchors.leftMargin: 7
            anchors.verticalCenter: parent.verticalCenter
            width: 15; height: 15
            name: tile.mic ? "microphone" : "microphone-off"
            color: tile.mic ? "#72d6ba" : "#ffaaa4"
        }
        Label {
            id: name
            anchors.verticalCenter: parent.verticalCenter
            anchors.left: parent.left
            anchors.leftMargin: 27
            width: parent.width - 33
            text: tile.local ? qsTr("You") : tile.title
            textFormat: Text.PlainText
            elide: Text.ElideRight
            font.pixelSize: 13
            font.weight: Font.Medium
        }
    }
}
