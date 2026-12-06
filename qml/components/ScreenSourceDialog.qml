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
        previewDelay.restart()
    }
    onAboutToHide: { previewDelay.stop(); controller.clearScreenPreviews() }
    onReadyChanged: if (visible) previewDelay.restart()
    function loadPreviews() {
        if (!visible) return
        const columns = Math.max(1, Math.round(sourceList.width / sourceList.cellWidth))
        const first = Math.max(0, Math.floor(sourceList.contentY / sourceList.cellHeight) * columns)
        const rows = Math.ceil((sourceList.height + sourceList.contentY % sourceList.cellHeight) / sourceList.cellHeight)
        const ids = []
        for (let i = first; i < Math.min(sourceList.count, first + rows * columns); ++i) {
            ids.push(sourceList.model[i].id)
        }
        controller.requestScreenPreviews(ids)
    }
    Timer { id: previewDelay; interval: 100; onTriggered: dialog.loadPreviews() }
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
            Layout.preferredHeight: Math.max(180, Math.min(344, dialog.parent.height - 256))
            clip: true
            cellWidth: width / Math.max(1, Math.floor(width / 190))
            cellHeight: 176
            cacheBuffer: 0
            model: categories.currentIndex === 0 ? dialog.screens : dialog.windows
            onModelChanged: if (dialog.visible) previewDelay.restart()
            onContentYChanged: if (dialog.visible) previewDelay.restart()
            onWidthChanged: if (dialog.visible) previewDelay.restart()
            onHeightChanged: if (dialog.visible) previewDelay.restart()
            delegate: ItemDelegate {
                id: entry
                required property var modelData
                readonly property string previewState: dialog.controller.screenPreviewStates[modelData.id] || "loading"
                width: sourceList.cellWidth - 8
                height: sourceList.cellHeight - 8
                highlighted: dialog.selectedSource === modelData.id
                enabled: dialog.ready
                Accessible.name: modelData.name
                contentItem: ColumnLayout {
                    spacing: 10
                    Rectangle {
                        Layout.fillWidth: true
                        Layout.fillHeight: true
                        Layout.minimumHeight: 96
                        color: "#111b25"
                        radius: 8
                        VideoView {
                            id: preview
                            objectName: "screenSourcePreview"
                            anchors.fill: parent
                            frames: dialog.controller.screenPreviewFrames
                            track: entry.modelData.id
                        }
                        Column {
                            anchors.centerIn: parent
                            visible: !preview.hasFrame
                            spacing: 6
                            BusyIndicator {
                                anchors.horizontalCenter: parent.horizontalCenter
                                width: 28; height: 28
                                running: !preview.hasFrame && entry.previewState === "loading" && dialog.visible
                                visible: running
                            }
                            Label {
                                text: entry.previewState === "unavailable" ? qsTr("Preview unavailable") : qsTr("Loading preview...")
                                color: "#b8c4d3"
                                font.pixelSize: 12
                            }
                        }
                    }
                    Label {
                        Layout.fillWidth: true
                        text: entry.modelData.name
                        textFormat: Text.PlainText
                        color: "#eef2f6"
                        horizontalAlignment: Text.AlignHCenter
                        maximumLineCount: 2
                        Layout.preferredHeight: 34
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
