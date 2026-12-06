import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import Meet.Backend 1.0

Dialog {
    id: dialog
    objectName: "screenSourceDialog"
    required property MeetingController controller
    property var sources: controller.screenSources
    readonly property var screens: sources.filter(source => source.kind === "screen")
    readonly property var windows: sources.filter(source => source.kind === "window")
    property string selectedSource: ""
    readonly property bool ready: controller.connectionState === "connected" && !controller.mediaBusy
    title: qsTr("Share screen")
    modal: true
    padding: 20
    background: Rectangle { color: "#202a35"; radius: 18; border.color: "#536379" }
    header: Label {
        text: dialog.title
        color: "#f4f7fb"
        font.pixelSize: 22
        font.weight: Font.DemiBold
        padding: 20
        bottomPadding: 8
    }
    onSourcesChanged: {
        if (!sources.some(source => source.id === selectedSource)) selectedSource = ""
    }
    onOpened: {
        selectedSource = ""
        controller.refreshScreenSources()
    }
    onAccepted: controller.startScreenShare(selectedSource)
    component SourceTab: TabButton {
        id: tab
        implicitHeight: 42
        contentItem: Label {
            text: tab.text
            color: tab.checked ? "#a1e9d4" : "#dbe3ee"
            horizontalAlignment: Text.AlignHCenter
            verticalAlignment: Text.AlignVCenter
            font.weight: Font.DemiBold
        }
        background: Rectangle {
            color: tab.checked ? "#2b463f" : tab.hovered ? "#344355" : "#26323f"
            radius: 8
            Rectangle { anchors.bottom: parent.bottom; width: parent.width; height: 2; color: "#72d6ba"; visible: tab.checked }
        }
    }
    contentItem: ColumnLayout {
        spacing: 16
        TabBar {
            id: categories
            objectName: "screenSourceTabs"
            Layout.fillWidth: true
            onCurrentIndexChanged: dialog.selectedSource = ""
            SourceTab { text: qsTr("Screens (%1)").arg(dialog.screens.length) }
            SourceTab { text: qsTr("Windows (%1)").arg(dialog.windows.length) }
        }
        GridView {
            id: sourceList
            objectName: "screenSourceList"
            Layout.fillWidth: true
            Layout.preferredHeight: 280
            clip: true
            cellWidth: width / Math.max(1, Math.floor(width / 190))
            cellHeight: 132
            model: categories.currentIndex === 0 ? dialog.screens : dialog.windows
            delegate: ItemDelegate {
                id: entry
                required property var modelData
                width: sourceList.cellWidth - 8
                height: sourceList.cellHeight - 8
                highlighted: dialog.selectedSource === modelData.id
                enabled: dialog.ready
                Accessible.name: modelData.name
                contentItem: ColumnLayout {
                    spacing: 10
                    MeetingIcon {
                        Layout.alignment: Qt.AlignHCenter
                        Layout.preferredWidth: 40
                        Layout.preferredHeight: 40
                        name: entry.modelData.kind === "screen" ? "screen" : "window"
                        color: entry.highlighted ? "#a1e9d4" : "#c5d0df"
                    }
                    Label {
                        Layout.fillWidth: true
                        text: entry.modelData.name
                        textFormat: Text.PlainText
                        color: "#eef2f6"
                        horizontalAlignment: Text.AlignHCenter
                        maximumLineCount: 2
                        wrapMode: Text.Wrap
                        elide: Text.ElideRight
                    }
                }
                background: Rectangle {
                    radius: 10
                    color: entry.highlighted ? "#2b463f" : entry.hovered ? "#344355" : "#26323f"
                    border.width: entry.highlighted || entry.visualFocus ? 2 : 1
                    border.color: entry.highlighted || entry.visualFocus ? "#72d6ba" : "#4b5a6d"
                }
                ToolTip.visible: hovered
                ToolTip.text: modelData.name
                onClicked: dialog.selectedSource = modelData.id
            }
            Label {
                anchors.centerIn: parent
                visible: sourceList.count === 0
                text: dialog.controller.mediaBusy ? qsTr("Loading...")
                    : categories.currentIndex === 0 ? qsTr("No screens available") : qsTr("No windows available")
                color: "#b8c4d3"
            }
            ScrollBar.vertical: ScrollBar {}
        }
    }
    footer: DialogButtonBox {
        alignment: Qt.AlignRight
        spacing: 8
        padding: 20
        background: Item {}
        Button {
            objectName: "refreshScreenSources"
            text: qsTr("Refresh")
            enabled: dialog.ready
            DialogButtonBox.buttonRole: DialogButtonBox.ResetRole
            onClicked: { dialog.selectedSource = ""; dialog.controller.refreshScreenSources() }
        }
        Button {
            id: confirm
            objectName: "confirmScreenShare"
            implicitWidth: 100
            text: qsTr("Share")
            enabled: dialog.ready && dialog.sources.some(source => source.id === dialog.selectedSource)
            DialogButtonBox.buttonRole: DialogButtonBox.AcceptRole
            contentItem: Label {
                text: confirm.text
                color: confirm.enabled ? "#10251e" : "#a8b4c3"
                horizontalAlignment: Text.AlignHCenter
                verticalAlignment: Text.AlignVCenter
            }
            background: Rectangle { radius: 8; color: confirm.enabled ? (confirm.hovered ? "#a1e9d4" : "#72d6ba") : "#2d3a49" }
        }
        Button {
            text: qsTr("Cancel")
            DialogButtonBox.buttonRole: DialogButtonBox.RejectRole
        }
        onAccepted: dialog.accept()
        onRejected: dialog.reject()
    }
}
