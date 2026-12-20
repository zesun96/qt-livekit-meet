import QtQuick
import QtQuick.Controls
import "../components"

AbstractButton {
    id: control
    required property string glyph
    required property string caption
    property bool selected: false
    property bool destructive: false
    property bool compact: false
    implicitWidth: compact ? 48 : 60
    implicitHeight: compact ? 48 : 72
    Accessible.name: caption
    Accessible.role: Accessible.Button
    opacity: enabled ? 1 : 0.48
    contentItem: Column {
        spacing: 5
        Rectangle {
            anchors.horizontalCenter: parent.horizontalCenter
            width: 46
            height: width
            radius: control.compact ? width / 2 : 15
            color: control.destructive ? "#f76568" : control.selected ? "#72d6ba"
                 : control.down ? "#405466" : "#283641"
            border.color: control.visualFocus ? "#d1fff2" : "#16ffffff"
            MeetingIcon {
                anchors.centerIn: parent
                name: control.glyph
                color: control.selected && !control.destructive ? "#10231f" : "#f4f8fa"
            }
        }
        Label {
            width: control.width
            visible: !control.compact
            text: control.caption
            horizontalAlignment: Text.AlignHCenter
            font.pixelSize: 12
            elide: Text.ElideRight
            color: control.destructive ? "#ff9094" : "#d6dfe5"
        }
    }
}
