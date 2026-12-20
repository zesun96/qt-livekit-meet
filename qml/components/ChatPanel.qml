import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import Meet.Backend 1.0

Rectangle {
    id: panel
    objectName: "chatPanel"
    required property MeetingController controller
    color: "#18212a"
    radius: 16
    border.color: "#303c49"
    readonly property bool canSend: controller.connectionState === "connected" && controller.canSendChat && !controller.chatSending

    ColumnLayout {
        anchors.fill: parent
        anchors.margins: 16
        spacing: 12
        RowLayout {
            Layout.fillWidth: true
            Label { text: qsTr("Chat"); font.pixelSize: 20; Layout.fillWidth: true }
            ToolButton { text: qsTr("Close"); onClicked: panel.controller.setChatOpen(false) }
        }
        ListView {
            id: messages
            objectName: "chatMessages"
            Layout.fillWidth: true
            Layout.fillHeight: true
            model: panel.controller.messages
            clip: true
            spacing: 10
            property bool followTail: true
            onMovementEnded: followTail = atYEnd
            onContentHeightChanged: if (followTail) Qt.callLater(() => positionViewAtEnd())
            delegate: Rectangle {
                id: bubble
                required property string senderName
                required property string body
                required property string sentAt
                required property bool isLocal
                required property bool deleted
                required property bool edited
                width: ListView.view.width
                implicitHeight: messageContent.implicitHeight + 20
                color: isLocal ? "#23443d" : "#222e39"
                radius: 10
                ColumnLayout {
                    id: messageContent
                    width: parent.width - 20
                    x: 10
                    y: 10
                    spacing: 6
                    Label {
                        Layout.fillWidth: true
                        text: bubble.senderName + (bubble.isLocal ? qsTr(" (You)") : "")
                        textFormat: Text.PlainText
                        font.bold: true
                        wrapMode: Text.WrapAnywhere
                    }
                    TextEdit {
                        Layout.fillWidth: true
                        text: bubble.deleted ? qsTr("Message deleted") : bubble.body
                        textFormat: TextEdit.PlainText
                        readOnly: true
                        selectByMouse: true
                        wrapMode: TextEdit.Wrap
                        color: "#eef2f6"
                        font.italic: bubble.deleted
                    }
                    Label {
                        text: bubble.sentAt + (bubble.edited && !bubble.deleted ? qsTr(" (edited)") : "")
                        font.pixelSize: 11
                        color: "#a4afbd"
                    }
                }
            }
            Label {
                anchors.centerIn: parent
                visible: panel.controller.messages.count === 0
                text: qsTr("No messages yet")
                color: "#a4afbd"
            }
            ScrollBar.vertical: ScrollBar {}
        }
        ScrollView {
            Layout.fillWidth: true
            Layout.preferredHeight: 90
            TextArea {
                id: draft
                objectName: "chatDraft"
                placeholderText: panel.controller.inPreview ? qsTr("Read-only chat in offline preview")
                    : panel.controller.connectionState === "connected" && !panel.controller.canSendChat
                    ? qsTr("Your token only allows reading chat") : qsTr("Message")
                color: enabled ? "#eef2f6" : "#a8b4c3"
                placeholderTextColor: "#a8b4c3"
                background: Rectangle { color: "#111b25"; radius: 8; border.color: draft.activeFocus ? "#72d6ba" : "#4b5a6d" }
                textFormat: TextEdit.PlainText
                wrapMode: TextEdit.Wrap
                selectByMouse: true
                enabled: panel.controller.connectionState === "connected" && panel.controller.canSendChat
                readOnly: panel.controller.chatSending
                Keys.onReturnPressed: event => {
                    if (!(event.modifiers & Qt.ShiftModifier)) {
                        panel.controller.sendChatMessage(text)
                        event.accepted = true
                    }
                }
            }
        }
        Button {
            objectName: "chatSendButton"
            Layout.fillWidth: true
            text: panel.controller.chatSending ? qsTr("Sending...") : qsTr("Send")
            enabled: panel.canSend && draft.text.trim().length > 0
            onClicked: panel.controller.sendChatMessage(draft.text)
        }
    }
    Connections {
        target: panel.controller
        function onChatMessageSent() { draft.clear() }
    }
}
