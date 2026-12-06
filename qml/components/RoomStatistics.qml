import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import Meet.Backend 1.0
import "StatisticsFormat.js" as Format

Button {
    id: control
    objectName: "roomStatisticsButton"
    required property MeetingController controller
    readonly property var statistics: controller.roomStatistics
    hoverEnabled: true
    Accessible.name: qsTr("Room connection statistics")
    onClicked: popup.visible ? popup.close() : popup.open()
    contentItem: RowLayout {
        spacing: 10
        ConnectionQuality { quality: control.statistics.connectionQuality ?? -1 }
        Label { text: control.controller.statusText }
        MeetingIcon { name: "chevron"; width: 16; height: 16; rotation: popup.visible ? 180 : 0 }
    }
    background: Rectangle {
        radius: 10
        color: control.hovered || popup.visible ? "#354355" : "#232e3a"
        border.color: control.visualFocus ? "#72d6ba" : "#3c4b5d"
    }
    Popup {
        id: popup
        objectName: "roomStatisticsPopup"
        x: control.width - width
        y: control.height + 8
        width: Math.min(360, control.Window.window ? control.Window.window.width - 32 : 360)
        padding: 18
        focus: true
        closePolicy: Popup.CloseOnEscape | Popup.CloseOnPressOutside
        background: Rectangle { color: "#232e3a"; radius: 14; border.color: "#536379" }
        contentItem: ColumnLayout {
            spacing: 12
            Label { text: qsTr("Room statistics"); font.pixelSize: 18; font.weight: Font.DemiBold }
            StatisticsRow { Layout.fillWidth: true; label: qsTr("State"); value: control.controller.statusText }
            RowLayout {
                Label { text: qsTr("Connection quality"); color: "#a8b4c3"; Layout.fillWidth: true }
                ConnectionQuality { id: quality; quality: control.statistics.connectionQuality ?? -1 }
                Label { text: quality.qualityText }
            }
            StatisticsRow { Layout.fillWidth: true; label: qsTr("Upload"); value: Format.bitrate(control.statistics.uploadBps) }
            StatisticsRow { Layout.fillWidth: true; label: qsTr("Download"); value: Format.bitrate(control.statistics.downloadBps) }
            StatisticsRow { Layout.fillWidth: true; label: qsTr("Participants"); value: Format.number(control.statistics.participants) }
            StatisticsRow { Layout.fillWidth: true; label: qsTr("Published tracks"); value: Format.number(control.statistics.publishedTracks) }
            StatisticsRow { Layout.fillWidth: true; label: qsTr("Subscribed tracks"); value: Format.number(control.statistics.subscribedTracks) }
            StatisticsRow { Layout.fillWidth: true; label: qsTr("Room SID"); value: control.statistics.sid || "—" }
            Label { text: qsTr("Media RTP · updates every second"); color: "#a8b4c3"; font.pixelSize: 12 }
        }
    }
}
