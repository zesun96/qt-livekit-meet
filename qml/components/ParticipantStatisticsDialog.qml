import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import "StatisticsFormat.js" as Format

Dialog {
    id: dialog
    objectName: "participantStatisticsDialog"
    property string participantName
    property string identity
    property string sid
    property int quality: -1
    property bool localParticipant: false
    property var tracks: []
    property bool reconnecting: false
    parent: Overlay.overlay
    anchors.centerIn: parent
    width: Math.min(620, parent ? parent.width - 32 : 620)
    height: Math.min(640, parent ? parent.height - 32 : 640)
    title: qsTr("RTC statistics · %1").arg(participantName)
    modal: true
    focus: true
    standardButtons: Dialog.Close
    background: Rectangle { color: "#232e3a"; radius: 14; border.color: "#536379" }
    contentItem: ColumnLayout {
        spacing: 10
        StatisticsRow { Layout.fillWidth: true; label: qsTr("Identity"); value: dialog.identity }
        StatisticsRow { Layout.fillWidth: true; label: qsTr("Participant SID"); value: dialog.sid || "—" }
        RowLayout {
            Label { text: qsTr("Connection quality"); color: "#a8b4c3"; Layout.fillWidth: true }
            ConnectionQuality { id: signal; quality: dialog.quality }
            Label { text: signal.qualityText }
            Button {
                text: qsTr("Copy")
                onClicked: { copyText.selectAll(); copyText.copy(); copyText.deselect() }
            }
        }
        Label {
            Layout.fillWidth: true
            text: dialog.reconnecting ? qsTr("Reconnecting… statistics unavailable.") : dialog.localParticipant
                ? qsTr("Local → server · updates every second") : qsTr("Server → this device · updates every second")
            color: "#a8b4c3"
            wrapMode: Text.WordWrap
        }
        ScrollView {
            Layout.fillWidth: true
            Layout.fillHeight: true
            contentWidth: availableWidth
            clip: true
            TextArea {
                id: report
                objectName: "participantRtcReport"
                text: Format.report(dialog.tracks)
                textFormat: TextEdit.PlainText
                readOnly: true
                selectByMouse: true
                wrapMode: TextEdit.WrapAnywhere
                font.family: "Consolas"
                font.pixelSize: 13
                background: Rectangle { color: "#1b232d"; radius: 8 }
            }
        }
        TextEdit {
            id: copyText
            visible: false
            textFormat: TextEdit.PlainText
            text: dialog.participantName + "\nIdentity: " + dialog.identity + "\nParticipant SID: " + dialog.sid
                + "\n" + signal.Accessible.name + "\n" + report.text
        }
    }
}
