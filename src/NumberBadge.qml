import QtQuick
import QtQuick.Controls

// The wallpaper's number as the background picker shows it: a dark pill
// with a gold rim, so "#26" here is the same "#26" there.
Rectangle {
    id: badge
    property string number: ""
    property int size: 13
    visible: number !== ""
    implicitWidth: Math.max(height, label.implicitWidth + size)
    implicitHeight: size * 1.75
    radius: height / 2
    color: Qt.rgba(0.07, 0.06, 0.05, 0.82)
    border.color: "#e8b84a"
    border.width: 1.5

    Label {
        id: label
        anchors.centerIn: parent
        text: badge.number
        textFormat: Text.PlainText
        color: "#f5cf6a"
        font.pixelSize: badge.size
        font.bold: true
    }
}
