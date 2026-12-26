import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import Meet.Backend 1.0

Rectangle {
    id: bar
    required property MeetingController controller
    readonly property bool mediaReady: controller.connectionState === "connected" && !controller.mediaBusy
    signal shareRequested()
    implicitHeight: 80
    color: "#19212b"
    radius: 18
    border.color: "#303d4c"

    component SettingsButton: ToolButton {
        implicitWidth: 28
        implicitHeight: 52
        property string hint
        hoverEnabled: true
        Accessible.name: hint
        ToolTip.visible: hovered
        ToolTip.text: hint
        ToolTip.delay: 600
        contentItem: Item { MeetingIcon { anchors.centerIn: parent; name: "chevron"; width: 16; height: 16 } }
        background: Rectangle {
            radius: 10
            color: parent.down || parent.hovered ? "#405063" : "#293543"
            border.color: parent.visualFocus ? "#a1e9d4" : "transparent"
        }
    }
    component DevicePopup: Popup {
        width: 360
        focus: true
        y: -height - 12
        padding: 18
        closePolicy: Popup.CloseOnEscape | Popup.CloseOnPressOutside
        background: Rectangle { color: "#232e3a"; radius: 14; border.color: "#536379" }
    }

    RowLayout {
        anchors.fill: parent
        anchors.margins: 14
        spacing: 12
        Item { Layout.fillWidth: true }
        Row {
            id: audioGroup
            spacing: 3
            MeetingButton {
                objectName: "microphoneButton"
                iconName: bar.controller.microphoneEnabled ? "microphone" : "microphone-off"
                off: !bar.controller.microphoneEnabled
                hint: bar.controller.microphoneEnabled ? qsTr("Turn microphone off") : qsTr("Turn microphone on")
                enabled: bar.mediaReady && (bar.controller.canPublishMicrophone || bar.controller.microphoneEnabled)
                onClicked: bar.controller.setMicrophoneEnabled(!bar.controller.microphoneEnabled)
            }
            SettingsButton {
                objectName: "audioSettingsButton"
                hint: qsTr("Microphone and speaker settings")
                onClicked: audioPopup.visible ? audioPopup.close() : audioPopup.open()
            }
            DevicePopup {
                id: audioPopup
                objectName: "audioSettingsPopup"
                onOpened: if (bar.mediaReady) bar.controller.refreshDevices()
                contentItem: ColumnLayout {
                    spacing: 12
                    Label { text: qsTr("Microphone"); font.weight: Font.DemiBold }
                    DeviceSelector {
                        objectName: "microphoneSelector"
                        Layout.fillWidth: true
                        model: bar.controller.audioInputs
                        selectedDevice: bar.controller.audioInputDevice
                        enabled: bar.mediaReady
                        Accessible.name: qsTr("Microphone")
                        onActivated: bar.controller.selectDevice("input", currentValue)
                    }
                    RowLayout {
                        Layout.topMargin: 8
                        Label { text: qsTr("Speaker"); font.weight: Font.DemiBold; Layout.fillWidth: true }
                        Switch {
                            id: speakerSwitch
                            objectName: "speakerToggle"
                            text: qsTr("Meeting audio")
                            checked: bar.controller.audioPlaybackEnabled
                            enabled: bar.mediaReady
                            indicator: Rectangle {
                                implicitWidth: 42
                                implicitHeight: 24
                                x: speakerSwitch.leftPadding
                                y: (speakerSwitch.height - height) / 2
                                radius: 12
                                color: speakerSwitch.checked ? (speakerSwitch.enabled ? "#72d6ba" : "#526f68") : "#3b4656"
                                border.color: speakerSwitch.visualFocus ? "#a1e9d4" : "#7b8b9f"
                                Rectangle {
                                    width: 18
                                    height: 18
                                    radius: 9
                                    x: speakerSwitch.checked ? parent.width - width - 3 : 3
                                    y: 3
                                    color: speakerSwitch.enabled ? "#f4f7fb" : "#bdc8d6"
                                }
                            }
                            onClicked: bar.controller.setAudioPlaybackEnabled(!bar.controller.audioPlaybackEnabled)
                        }
                    }
                    DeviceSelector {
                        objectName: "speakerSelector"
                        Layout.fillWidth: true
                        model: bar.controller.audioOutputs
                        selectedDevice: bar.controller.audioOutputDevice
                        enabled: bar.mediaReady
                        Accessible.name: qsTr("Speaker")
                        onActivated: bar.controller.selectDevice("output", currentValue)
                    }
                }
            }
        }
        Row {
            spacing: 3
            MeetingButton {
                objectName: "cameraButton"
                iconName: bar.controller.cameraEnabled ? "camera" : "camera-off"
                off: !bar.controller.cameraEnabled
                hint: bar.controller.cameraEnabled ? qsTr("Turn camera off") : qsTr("Turn camera on")
                enabled: bar.mediaReady && (bar.controller.canPublishCamera || bar.controller.cameraEnabled)
                onClicked: bar.controller.setCameraEnabled(!bar.controller.cameraEnabled)
            }
            SettingsButton {
                objectName: "cameraSettingsButton"
                hint: qsTr("Camera settings")
                onClicked: cameraPopup.visible ? cameraPopup.close() : cameraPopup.open()
            }
            DevicePopup {
                id: cameraPopup
                objectName: "cameraSettingsPopup"
                x: Math.min(0, bar.width - parent.x - width - 28)
                onOpened: if (bar.mediaReady) bar.controller.refreshDevices()
                contentItem: ColumnLayout {
                    spacing: 12
                    Label { text: qsTr("Camera"); font.weight: Font.DemiBold }
                    DeviceSelector {
                        objectName: "cameraSelector"
                        Layout.fillWidth: true
                        model: bar.controller.cameras
                        selectedDevice: bar.controller.cameraDevice
                        enabled: bar.mediaReady
                        Accessible.name: qsTr("Camera")
                        onActivated: bar.controller.selectDevice("camera", currentValue)
                    }
                    RowLayout {
                        visible: bar.controller.cameraResolutions.length > 0
                        spacing: 12
                        ColumnLayout {
                            Layout.fillWidth: true
                            Label { text: qsTr("Resolution"); font.weight: Font.DemiBold }
                            DeviceSelector {
                                objectName: "resolutionSelector"
                                Layout.fillWidth: true
                                model: bar.controller.cameraResolutions
                                selectedDevice: bar.controller.cameraResolution
                                enabled: bar.mediaReady
                                Accessible.name: qsTr("Resolution")
                                onActivated: bar.controller.selectCameraMode(currentValue, 0)
                            }
                        }
                        ColumnLayout {
                            Layout.preferredWidth: 118
                            Label { text: qsTr("Frame rate"); font.weight: Font.DemiBold }
                            DeviceSelector {
                                objectName: "frameRateSelector"
                                Layout.fillWidth: true
                                model: bar.controller.cameraRates
                                selectedDevice: String(bar.controller.cameraFps)
                                enabled: bar.mediaReady
                                Accessible.name: qsTr("Frame rate")
                                onActivated: bar.controller.selectCameraMode(bar.controller.cameraResolution, Number(currentValue))
                            }
                        }
                    }
                }
            }
        }
        MeetingButton {
            objectName: "screenShareButton"
            readonly property bool sharing: bar.controller.screenSharing || bar.controller.screenPending
            hint: bar.controller.screenPending ? qsTr("Cancel screen selection") : sharing ? qsTr("Stop sharing") : qsTr("Share screen")
            iconName: sharing ? "stop" : "screen"
            active: sharing
            enabled: bar.mediaReady && (bar.controller.canPublishScreen || sharing)
            onClicked: {
                if (sharing) bar.controller.stopScreenShare()
                else if (bar.controller.systemScreenPicker) bar.controller.startScreenShare("portal:desktop")
                else bar.shareRequested()
            }
        }
        MeetingButton {
            objectName: "chatButton"
            iconName: "chat"
            active: bar.controller.chatOpen
            badge: bar.controller.unreadMessages
            hint: bar.controller.chatOpen ? qsTr("Close chat") : qsTr("Open chat")
            onClicked: bar.controller.setChatOpen(!bar.controller.chatOpen)
        }
        Item { Layout.fillWidth: true }
        Rectangle { implicitWidth: 1; implicitHeight: 36; color: "#3c4959" }
        MeetingButton {
            objectName: "leaveButton"
            iconName: "leave"
            destructive: true
            hint: bar.controller.inPreview ? qsTr("Exit preview") : qsTr("Leave meeting")
            enabled: bar.controller.connectionState !== "disconnecting"
            onClicked: bar.controller.leave()
        }
    }
}
