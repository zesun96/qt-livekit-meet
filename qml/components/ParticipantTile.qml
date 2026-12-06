import QtQuick
import QtQuick.Controls

Rectangle {
    id: tile
    required property string participantName
    property bool localParticipant: false
    property bool participantSpeaking: false
    color: "#1b232d"
    radius: 20
    border.color: participantSpeaking ? "#72d6ba" : "#303c49"
    border.width: participantSpeaking ? 3 : 1

    Rectangle {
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

    Label {
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.bottom: parent.bottom
        anchors.margins: 20
        text: tile.participantName + (tile.localParticipant ? qsTr(" (You)") : "")
        font.pixelSize: 16
        elide: Text.ElideRight
    }
}
