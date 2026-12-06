import QtQuick

Item {
    id: indicator
    property int quality: -1
    readonly property string qualityText: quality < 0 ? qsTr("Unknown") : quality === 0 ? qsTr("Lost")
        : quality === 1 ? qsTr("Poor") : quality === 3 ? qsTr("Good") : qsTr("Excellent")
    readonly property color signalColor: quality < 0 ? "#a8b4c3" : quality <= 1 ? "#ffaaa4"
        : quality === 3 ? "#efce7b" : "#72d6ba"
    implicitWidth: 24
    implicitHeight: 20
    Accessible.role: Accessible.Indicator
    Accessible.name: qsTr("Connection quality: %1").arg(qualityText)
    Row {
        anchors.bottom: parent.bottom
        spacing: 2
        Repeater {
            model: 4
            Rectangle {
                required property int index
                width: 4
                height: 5 + index * 5
                anchors.bottom: parent.bottom
                radius: 1
                color: indicator.quality > index ? indicator.signalColor : "#536071"
            }
        }
    }
}
