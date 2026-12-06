import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import Meet.Backend 1.0

Item {
    id: page
    objectName: "joinPage"
    required property MeetingController controller

    RowLayout {
        anchors.centerIn: parent
        width: Math.min(parent.width, 900)
        spacing: 48

        ColumnLayout {
            Layout.fillWidth: true
            spacing: 16
            Label {
                text: "Meet."
                font.pixelSize: 64
                font.weight: Font.DemiBold
                color: "#72d6ba"
            }
            Label {
                Layout.fillWidth: true
                text: qsTr("A place to connect.")
                font.pixelSize: 26
                wrapMode: Text.WordWrap
            }
        }

        ColumnLayout {
            Layout.preferredWidth: 440
            spacing: 14

            Label { text: qsTr("Join a meeting"); font.pixelSize: 26 }
            GridLayout {
                Layout.fillWidth: true
                columns: 2
                columnSpacing: 16
                rowSpacing: 14

                Label { text: qsTr("Server URL") }
                TextField {
                    id: urlField
                    objectName: "urlField"
                    Layout.fillWidth: true
                    text: "http://127.0.0.1:7880/rtc"
                    Accessible.name: qsTr("Server URL")
                }
                Label { text: qsTr("Participant token") }
                TextField {
                    id: tokenField
                    objectName: "tokenField"
                    Layout.fillWidth: true
                    echoMode: TextInput.Password
                    selectByMouse: true
                    Accessible.name: qsTr("Participant token")
                }
            }
            Label {
                Layout.fillWidth: true
                visible: text.length > 0
                text: page.controller.errorMessage
                color: "#ffaaa4"
                wrapMode: Text.WordWrap
                Accessible.role: Accessible.AlertMessage
            }
            Button {
                objectName: "joinButton"
                Layout.fillWidth: true
                text: qsTr("Join")
                highlighted: true
                onClicked: {
                    const token = tokenField.text
                    tokenField.clear()
                    page.controller.join(urlField.text, token)
                }
            }
        }
    }
}
