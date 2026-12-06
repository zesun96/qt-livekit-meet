import QtQuick
import QtQuick.Controls

Button {
    id: control
    property string iconName: "microphone"
    property bool active: false
    property bool off: false
    property bool destructive: false
    property int badge: 0
    required property string hint
    implicitWidth: 52
    implicitHeight: 52
    hoverEnabled: true
    Accessible.name: hint
    ToolTip.visible: hovered
    ToolTip.text: hint
    ToolTip.delay: 600
    contentItem: Item {
        MeetingIcon {
            anchors.centerIn: parent
            name: control.iconName
            color: !control.enabled ? "#a8b4c3" : control.off ? "#ffb9b9" : "#f4f7fb"
        }
    }
    background: Rectangle {
        radius: 12
        color: !control.enabled ? "#242d38" : control.destructive ? (control.hovered ? "#d55159" : "#b93842")
            : control.down ? "#405063" : control.active ? "#285348" : control.off ? "#492c34"
            : control.hovered ? "#354355" : "#293543"
        border.width: control.visualFocus ? 2 : 1
        border.color: control.visualFocus ? "#a1e9d4" : control.active ? "#66c9ab" : "transparent"
    }
    Rectangle {
        visible: control.badge > 0
        anchors.top: parent.top
        anchors.right: parent.right
        anchors.margins: 4
        width: Math.max(18, count.implicitWidth + 8)
        height: 18
        radius: 9
        color: "#a1e9d4"
        Label { id: count; anchors.centerIn: parent; text: control.badge > 99 ? "99+" : control.badge; color: "#10251e"; font.pixelSize: 11 }
    }
}
