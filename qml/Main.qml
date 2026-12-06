import QtQuick
import QtQuick.Controls
import Meet.Backend 1.0
import "pages"

ApplicationWindow {
    id: window
    width: 1120
    height: 760
    minimumWidth: 760
    minimumHeight: 600
    visible: true
    title: "Qt LiveKit Meet"
    color: "#101419"
    palette.windowText: "#eef2f6"
    palette.text: "#eef2f6"
    palette.buttonText: "#eef2f6"
    palette.button: "#283340"
    palette.base: "#1b232d"
    palette.highlight: "#72d6ba"
    palette.highlightedText: "#101419"
    font.family: "Segoe UI"

    // The controller outlives the QML engine. Credentials remain in memory only.
    property MeetingController controller: meetingController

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
