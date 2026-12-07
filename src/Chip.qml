import QtQuick
import QtQuick.Controls

// A rounded choice: presets, the part of the day, a filter.
AbstractButton {
    id: chip
    property string glyph: ""
    property string tip: ""
    property bool compact: false
    checkable: false
    focusPolicy: Qt.NoFocus
    hoverEnabled: true
    implicitHeight: compact ? 26 : 32
    implicitWidth: row.implicitWidth + (compact ? 20 : 28)

    ToolTip.visible: hovered && tip !== ""
    ToolTip.text: tip
    ToolTip.delay: 450

    background: Rectangle {
        radius: theme.radius > 0 ? height / 2 : 0
        color: chip.checked ? theme.accent
             : chip.hovered ? Qt.rgba(theme.foreground.r, theme.foreground.g, theme.foreground.b, 0.12)
             : Qt.rgba(theme.foreground.r, theme.foreground.g, theme.foreground.b, 0.06)
        border.width: chip.checked ? 0 : 1
        border.color: Qt.rgba(theme.foreground.r, theme.foreground.g, theme.foreground.b, 0.14)
        Behavior on color { ColorAnimation { duration: 120 } }
    }

    contentItem: Item {
        Row {
            id: row
            anchors.centerIn: parent
            spacing: 6
            Glyph {
                visible: chip.glyph !== ""
                text: chip.glyph
                size: chip.compact ? 13 : 15
                color: chip.checked ? theme.accentForeground : theme.foreground
                anchors.verticalCenter: parent.verticalCenter
            }
            Label {
                text: chip.text
                textFormat: Text.PlainText
                font.pixelSize: chip.compact ? 12 : 13
                font.bold: chip.checked
                color: chip.checked ? theme.accentForeground : theme.foreground
                anchors.verticalCenter: parent.verticalCenter
            }
        }
    }
}
