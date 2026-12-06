import QtQuick
import QtQuick.Controls

ComboBox {
    id: control
    property string selectedDevice: ""
    textRole: "label"
    valueRole: "id"
    implicitHeight: 40
    indicator: MeetingIcon {
        name: "chevron"
        rotation: 180
        width: 16
        height: 16
        x: control.width - width - 12
        y: (control.height - height) / 2
        color: control.enabled ? "#eef2f6" : "#a8b4c3"
    }
    currentIndex: {
        const devices = model || []
        for (let i = 0; i < devices.length; ++i) {
            if (devices[i].id === selectedDevice) return i
        }
        return -1
    }
    contentItem: Label {
        text: control.count > 0 ? control.displayText : qsTr("No devices available")
        textFormat: Text.PlainText
        color: control.enabled ? "#eef2f6" : "#a8b4c3"
        elide: Text.ElideRight
        verticalAlignment: Text.AlignVCenter
        leftPadding: 12
        rightPadding: control.indicator.width + 12
    }
    delegate: ItemDelegate {
        required property var modelData
        required property int index
        width: control.width
        highlighted: control.highlightedIndex === index
        contentItem: Label {
            text: modelData.label
            textFormat: Text.PlainText
            elide: Text.ElideRight
            color: "#eef2f6"
            font.weight: control.currentIndex === index ? Font.DemiBold : Font.Normal
        }
        background: Rectangle { color: highlighted ? "#355249" : "#24303c" }
    }
    background: Rectangle {
        radius: 8
        color: "#18212b"
        border.color: control.visualFocus ? "#72d6ba" : "#4b5a6d"
    }
    popup.background: Rectangle { color: "#24303c"; radius: 8; border.color: "#4b5a6d" }
}
