import QtQuick
import QtQuick.Controls
import Meet.Backend 1.0

ApplicationWindow {
    id: window
    width: 390
    height: 844
    minimumWidth: 300
    minimumHeight: 300
    visible: true
    color: "#101419"
    title: applicationInfo.name
    font.pixelSize: 15
    palette.window: "#18212b"
    palette.base: "#111920"
    palette.text: "#f4f8fa"
    palette.windowText: "#f4f8fa"
    palette.buttonText: "#f4f8fa"
    palette.button: "#26323e"
    palette.placeholderText: "#91a1b1"
    palette.highlight: "#72d6ba"
    palette.highlightedText: "#101419"
    property MeetingController controller: meetingController
    Component.onCompleted: {
        if (Qt.platform.os === "android" || Qt.platform.os === "ios")
            showMaximized()
    }
    onClosing: close => {
        if (!controller.meetingVisible) return
        close.accepted = false
        if (controller.chatOpen) controller.setChatOpen(false)
        else controller.leave()
    }
    Loader {
        anchors.fill: parent
        sourceComponent: window.controller.meetingVisible ? room : lobby
    }
    Component {
        id: lobby
        MobileJoin { controller: window.controller }
    }
    Component {
        id: room
        MobileMeeting { controller: window.controller }
    }
}
