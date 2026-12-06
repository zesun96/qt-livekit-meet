import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import Meet.Backend 1.0

Dialog {
    id: dialog
    objectName: "screenSourceDialog"
    required property MeetingController controller
    property string selectedSource: ""
    readonly property bool ready: controller.connectionState === "connected" && !controller.mediaBusy
    title: qsTr("Share screen")
    modal: true
    onOpened: {
        selectedSource = ""
        controller.refreshScreenSources()
    }
    onAccepted: controller.startScreenShare(selectedSource)
    contentItem: ColumnLayout {
        spacing: 12
        ListView {
            objectName: "screenSourceList"
            Layout.fillWidth: true
            Layout.preferredHeight: 280
            clip: true
            model: dialog.controller.screenSources
            delegate: ItemDelegate {
                id: sourceEntry
                required property var modelData
                width: ListView.view.width
                highlighted: dialog.selectedSource === modelData.id
                enabled: dialog.ready
                contentItem: Label {
                    text: sourceEntry.modelData.label
                    textFormat: Text.PlainText
                    elide: Text.ElideRight
                }
                onClicked: dialog.selectedSource = modelData.id
            }
            Label {
                anchors.centerIn: parent
                visible: dialog.controller.screenSources.length === 0
                text: dialog.controller.mediaBusy ? qsTr("Loading...") : qsTr("No shareable sources")
                color: "#a4afbd"
            }
            ScrollBar.vertical: ScrollBar {}
        }
        Button {
            text: qsTr("Refresh")
            enabled: dialog.ready
            onClicked: { dialog.selectedSource = ""; dialog.controller.refreshScreenSources() }
        }
    }
    footer: DialogButtonBox {
        Button {
            objectName: "confirmScreenShare"
            text: qsTr("Share")
            enabled: dialog.ready && dialog.selectedSource.length > 0
            DialogButtonBox.buttonRole: DialogButtonBox.AcceptRole
        }
        Button {
            text: qsTr("Cancel")
            DialogButtonBox.buttonRole: DialogButtonBox.RejectRole
        }
        onAccepted: dialog.accept()
        onRejected: dialog.reject()
    }
}
