import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import Meet.Backend 1.0

Dialog {
    id: dialog
    objectName: "aboutDialog"
    required property ApplicationInfo info
    title: qsTr("About")
    modal: true
    padding: 24
    standardButtons: Dialog.Close
    background: Rectangle { color: "#202a35"; radius: 16; border.color: "#536379" }
    header: Label {
        text: dialog.title
        font.pixelSize: 20
        font.weight: Font.DemiBold
        padding: 24
        bottomPadding: 0
    }
    contentItem: ColumnLayout {
        spacing: 24
        RowLayout {
            spacing: 16
            Image { source: "qrc:/branding/app-icon.png"; Layout.preferredWidth: 64; Layout.preferredHeight: 64 }
            ColumnLayout {
                Layout.fillWidth: true
                spacing: 6
                Label { text: dialog.info.name; font.pixelSize: 22; font.weight: Font.DemiBold }
                Label { objectName: "aboutVersion"; text: dialog.info.version; color: "#a1e9d4"; font.pixelSize: 16 }
            }
        }
        ScrollView {
            Layout.fillWidth: true
            Layout.preferredHeight: Math.min(dependencies.implicitHeight, Math.max(140, dialog.parent.height - 300))
            contentWidth: availableWidth
            clip: true
            ColumnLayout {
                id: dependencies
                width: parent.width
                spacing: 0
                Repeater {
                    objectName: "aboutDependencies"
                    model: dialog.info.dependencies
                    delegate: Rectangle {
                        required property var modelData
                        Layout.fillWidth: true
                        implicitHeight: Math.max(44, row.implicitHeight + 20)
                        color: "transparent"
                        Rectangle { width: parent.width; height: 1; color: "#384757" }
                        RowLayout {
                            id: row
                            anchors.left: parent.left
                            anchors.right: parent.right
                            anchors.verticalCenter: parent.verticalCenter
                            spacing: 16
                            Label { text: modelData.name; textFormat: Text.PlainText; Layout.fillWidth: true }
                            TextEdit {
                                text: modelData.version
                                textFormat: TextEdit.PlainText
                                readOnly: true
                                selectByMouse: true
                                color: "#c7d4e3"
                                font.pixelSize: 14
                            }
                        }
                    }
                }
            }
        }
    }
}
