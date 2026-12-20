import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import Meet.Backend 1.0
import "../components"

Flickable {
    id: page
    objectName: "mobileJoin"
    required property MeetingController controller
    readonly property bool wide: width > height && width > 580
    readonly property bool active: mobileActions.previewing
    readonly property string error: mobileActions.error || controller.errorMessage
    contentWidth: width
    contentHeight: Math.max(height, body.implicitHeight + 40)
    boundsBehavior: Flickable.StopAtBounds
    clip: true
    function submit() {
        const secret = token.text
        token.clear()
        Qt.inputMethod.hide()
        mobileActions.join(url.text, secret)
    }
    function reveal(field) {
        Qt.callLater(() => {
            const top = field.mapToItem(page.contentItem, 0, 0).y
            page.contentY = Math.max(0, Math.min(page.contentHeight - page.height,
                Math.max(top + field.height + 16 - page.height, Math.min(page.contentY, top - 16))))
        })
    }
    onHeightChanged: {
        if (token.activeFocus) reveal(token)
        else if (url.activeFocus) reveal(url)
    }
    GridLayout {
        id: body
        anchors.horizontalCenter: parent.horizontalCenter
        y: Math.max(16, (page.height - implicitHeight) / 2)
        width: Math.min(page.wide ? 960 : 480, page.width - 40)
        columns: page.wide ? 2 : 1
        columnSpacing: 28
        rowSpacing: 24
        ColumnLayout {
            Layout.fillWidth: true
            Layout.preferredWidth: 360
            spacing: 16
            RowLayout {
                Layout.fillWidth: true
                Label {
                    text: "Meet."
                    font.pixelSize: 36
                    font.weight: Font.Bold
                    font.letterSpacing: -1.5
                    color: "#72d6ba"
                    Layout.fillWidth: true
                }
                AbstractButton {
                    implicitWidth: 42
                    implicitHeight: 44
                    Accessible.name: qsTr("About Meet")
                    onClicked: about.open()
                    MeetingIcon { anchors.centerIn: parent; name: "info"; color: "#a6b8c5" }
                }
            }
            Rectangle {
                id: view
                Layout.fillWidth: true
                Layout.preferredHeight: Math.max(158, Math.min(340, page.height - (page.wide ? 108 : 503)))
                radius: 24
                gradient: Gradient {
                    GradientStop { position: 0; color: "#233e44" }
                    GradientStop { position: 1; color: "#17232e" }
                }
                border.color: "#334952"
                Column {
                    visible: !page.active
                    anchors.centerIn: parent
                    anchors.verticalCenterOffset: -26
                    spacing: 10
                    Rectangle {
                        width: Math.min(94, view.height * 0.34)
                        height: width
                        radius: width / 2
                        anchors.horizontalCenter: parent.horizontalCenter
                        color: "#254d4e"
                        border.color: "#38706a"
                        MeetingIcon { anchors.centerIn: parent; name: "person"; color: "#96e3cd"; width: parent.width * 0.55; height: width }
                    }
                    Label { text: qsTr("Camera off"); font.pixelSize: 14; color: "#c5d8da"; anchors.horizontalCenter: parent.horizontalCenter }
                }
                VideoView {
                    anchors.fill: parent
                    frames: page.controller.videoFrames
                    track: "prejoin"
                    mirrored: mobileActions.front
                    visible: page.active
                }
                Row {
                    anchors.horizontalCenter: parent.horizontalCenter
                    anchors.bottom: parent.bottom
                    anchors.bottomMargin: 12
                    spacing: 12
                    CallControl {
                        compact: true
                        caption: mobileActions.readyMic ? qsTr("Join muted") : qsTr("Join with microphone")
                        selected: mobileActions.readyMic
                        glyph: selected ? "microphone" : "microphone-off"
                        enabled: mobileActions.hasCapture && !mobileActions.busy
                        onClicked: mobileActions.toggleMicrophone()
                    }
                    CallControl {
                        compact: true
                        caption: page.active ? qsTr("Stop preview") : qsTr("Preview camera")
                        selected: page.active
                        glyph: selected ? "camera" : "camera-off"
                        enabled: mobileActions.hasCapture && !mobileActions.busy
                        onClicked: mobileActions.toggleCamera()
                    }
                }
            }
        }
        ColumnLayout {
            Layout.fillWidth: true
            Layout.preferredWidth: 360
            spacing: 10
            Label {
                text: qsTr("Join a meeting")
                font.pixelSize: 26
                font.weight: Font.DemiBold
                Layout.bottomMargin: 5
            }
            Label { text: qsTr("Server URL"); color: "#becbd4"; font.pixelSize: 14 }
            TextField {
                id: url
                objectName: "mobileUrl"
                Layout.fillWidth: true
                Layout.preferredHeight: 50
                leftPadding: 14
                placeholderText: "wss://your-server"
                Accessible.name: qsTr("Server URL")
                inputMethodHints: Qt.ImhUrlCharactersOnly | Qt.ImhNoPredictiveText
                onAccepted: token.forceActiveFocus()
                onActiveFocusChanged: if (activeFocus) page.reveal(url)
                background: Rectangle {
                    radius: 13; border.color: url.activeFocus ? "#72d6ba" : "#334250"; color: "#1a242f"
                }
            }
            Label { text: qsTr("Participant token"); color: "#becbd4"; font.pixelSize: 14; Layout.topMargin: 3 }
            TextField {
                id: token
                objectName: "mobileToken"
                Layout.fillWidth: true
                Layout.preferredHeight: 50
                leftPadding: 14
                rightPadding: 48
                placeholderText: qsTr("Paste your token")
                Accessible.name: qsTr("Participant token")
                echoMode: revealButton.down ? TextInput.Normal : TextInput.Password
                inputMethodHints: Qt.ImhSensitiveData | Qt.ImhNoPredictiveText | Qt.ImhNoAutoUppercase
                onActiveFocusChanged: if (activeFocus) page.reveal(token)
                onAccepted: if (join.enabled) page.submit()
                background: Rectangle {
                    radius: 13; border.color: token.activeFocus ? "#72d6ba" : "#334250"; color: "#1a242f"
                }
                AbstractButton {
                    id: revealButton
                    anchors.right: parent.right
                    width: 48; height: parent.height
                    Accessible.name: qsTr("Hold to show token")
                    MeetingIcon { anchors.centerIn: parent; name: "eye"; color: "#a6b8c5"; width: 21; height: 21 }
                }
            }
            Label {
                Layout.fillWidth: true
                visible: text.length > 0
                text: page.error
                textFormat: Text.PlainText
                color: "#ffaaa4"
                wrapMode: Text.Wrap
            }
            Button {
                id: join
                objectName: "mobileJoinButton"
                Layout.fillWidth: true
                Layout.preferredHeight: 54
                Layout.topMargin: 10
                text: qsTr("Join meeting")
                enabled: page.controller.livekitAvailable && !mobileActions.busy
                onClicked: page.submit()
                background: Rectangle { radius: 15; color: !join.enabled ? "#425953" : join.down ? "#53bfa2" : "#72d6ba" }
                contentItem: Label {
                    color: "#0e211e"; font.pixelSize: 17; font.weight: Font.DemiBold; text: join.text
                    horizontalAlignment: Text.AlignHCenter; verticalAlignment: Text.AlignVCenter
                }
            }
            AbstractButton {
                id: offline
                objectName: "offlinePreview"
                Accessible.name: text
                Layout.alignment: Qt.AlignHCenter
                implicitHeight: 46
                implicitWidth: 220
                text: qsTr("Explore offline preview")
                enabled: !mobileActions.busy
                onClicked: { token.clear(); Qt.inputMethod.hide(); mobileActions.preview() }
                contentItem: Label {
                    text: offline.text; color: offline.down ? "#72d6ba" : "#b7c9d3"; font.pixelSize: 14
                    horizontalAlignment: Text.AlignHCenter; verticalAlignment: Text.AlignVCenter
                }
            }
        }
    }
    Dialog {
        id: about
        parent: Overlay.overlay
        anchors.centerIn: parent
        modal: true
        width: Math.min(370, page.width - 32)
        title: qsTr("Qt LiveKit Meet")
        implicitHeight: 184
        standardButtons: Dialog.Close
        contentItem: Label {
            text: qsTr("App %1\nLiveKit Client C++ %2").arg(applicationInfo.version).arg(page.controller.sdkVersion)
            wrapMode: Text.WordWrap
        }
    }
}
