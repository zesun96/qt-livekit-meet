import QtQuick
import QtQuick.Controls
import Meet.Backend 1.0
import "pages"
import "components"

ApplicationWindow {
    id: window
    width: 1120
    height: 760
    minimumWidth: 760
    minimumHeight: 600
    visible: true
    title: applicationInfo.name + " " + applicationInfo.version
    color: "#101419"
    palette.window: "#232e3a"
    palette.windowText: "#eef2f6"
    palette.text: "#eef2f6"
    palette.buttonText: "#eef2f6"
    palette.button: "#283340"
    palette.base: "#1b232d"
    palette.alternateBase: "#24303c"
    palette.placeholderText: "#a8b4c3"
    palette.light: "#48596d"
    palette.midlight: "#3c4b5d"
    palette.mid: "#536379"
    palette.dark: "#101820"
    palette.shadow: "#0a1016"
    palette.highlight: "#72d6ba"
    palette.highlightedText: "#101419"
    palette.disabled.windowText: "#a8b4c3"
    palette.disabled.text: "#a8b4c3"
    palette.disabled.buttonText: "#a8b4c3"
    palette.disabled.placeholderText: "#a8b4c3"
    palette.disabled.button: "#242d38"
    palette.disabled.base: "#18212b"
    font.family: "Segoe UI"
    font.pixelSize: 14

    // The controller outlives the QML engine. Credentials remain in memory only.
    property MeetingController controller: meetingController

    menuBar: MenuBar {
        Menu {
            title: qsTr("Help")
            Action {
                objectName: "aboutAction"
                text: qsTr("About Qt LiveKit Meet")
                shortcut: "F1"
                onTriggered: aboutDialog.open()
            }
        }
        background: Rectangle { color: "#19212b" }
    }

    AboutDialog {
        id: aboutDialog
        parent: Overlay.overlay
        anchors.centerIn: parent
        width: Math.min(560, parent.width - 48)
        info: applicationInfo
    }

    Loader {
        anchors.fill: parent
        anchors.margins: 32
        sourceComponent: window.controller.meetingVisible ? meetingPage : joinPage
    }

    Component {
        id: joinPage
        JoinPage { controller: window.controller }
    }
    Component {
        id: meetingPage
        MeetingPage { controller: window.controller }
    }
}
