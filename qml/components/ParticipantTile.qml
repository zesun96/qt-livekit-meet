import QtQuick
import QtQuick.Controls
import Meet.Backend 1.0

Rectangle {
    id: tile
    required property string participantName
    property bool localParticipant: false
    property bool participantSpeaking: false
    property bool microphoneOn: false
    property string videoTrack: ""
    property VideoFrames frames
    property string participantIdentity
    property string participantSessionId
    property int quality: -1
    property var statistics: []
    property bool reconnecting: false
    color: "#1b232d"
    radius: 20
    border.color: participantSpeaking ? "#72d6ba" : "#303c49"
    border.width: participantSpeaking ? 3 : 1

    Rectangle {
        visible: !video.hasFrame
        anchors.centerIn: parent
        width: 96
        height: 96
        radius: 48
        color: "#2b4c46"
        Label {
            anchors.centerIn: parent
            text: tile.participantName.trim().slice(0, 1).toUpperCase()
            font.pixelSize: 40
            color: "#a5efda"
        }
    }

    VideoView {
        id: video
        objectName: "participantVideo"
        anchors.fill: parent
        anchors.margins: 3
        frames: tile.frames
        track: tile.videoTrack
        mirrored: tile.localParticipant
    }

    Rectangle {
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.bottom: parent.bottom
        height: 52
        radius: 16
        color: "#b0101419"
    }

    Label {
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.bottom: parent.bottom
        anchors.margins: 20
        text: tile.participantName + (tile.localParticipant ? qsTr(" (You)") : "")
              + (tile.microphoneOn ? "" : qsTr(" · Mic off"))
        textFormat: Text.PlainText
        font.pixelSize: 16
        elide: Text.ElideRight
    }

    Button {
        id: statisticsButton
        objectName: "participantStatisticsButton"
        anchors.top: parent.top
        anchors.right: parent.right
        anchors.margins: 12
        implicitWidth: 44
        implicitHeight: 36
        hoverEnabled: true
        Accessible.name: qsTr("RTC statistics for %1").arg(tile.participantName)
        ToolTip.visible: hovered
        ToolTip.text: signal.qualityText + " · " + qsTr("RTC statistics")
        onClicked: details.open()
        contentItem: ConnectionQuality { id: signal; quality: tile.reconnecting ? -1 : tile.quality }
        background: Rectangle {
            color: statisticsButton.hovered ? "#354355" : "#d0101419"
            radius: 8
            border.color: statisticsButton.visualFocus ? "#72d6ba" : "#536071"
        }
    }
    ParticipantStatisticsDialog {
        id: details
        participantName: tile.participantName
        identity: tile.participantIdentity
        sid: tile.participantSessionId
        quality: tile.reconnecting ? -1 : tile.quality
        localParticipant: tile.localParticipant
        tracks: tile.statistics
        reconnecting: tile.reconnecting
    }
}
