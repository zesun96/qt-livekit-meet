import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

RowLayout {
    property string label
    property string value: "—"
    spacing: 20
    Label { text: parent.label; color: "#a8b4c3" }
    Label {
        Layout.fillWidth: true
        text: parent.value
        textFormat: Text.PlainText
        horizontalAlignment: Text.AlignRight
        wrapMode: Text.WrapAnywhere
    }
}
