import QtQuick
import QtQuick.Controls

// A secondary action that still looks like a button: an outline, an icon
// and a few words.
AbstractButton {
    id: pill
    property string glyph: ""
    property string tip: ""
    implicitHeight: 38
    implicitWidth: row.implicitWidth + 30
    focusPolicy: Qt.NoFocus
    hoverEnabled: true

    ToolTip.visible: hovered && tip !== ""
    ToolTip.text: tip
    ToolTip.delay: 450

    background: Rectangle {
        radius: theme.radius > 0 ? height / 2 : 0
        color: pill.down ? Qt.rgba(theme.accent.r, theme.accent.g, theme.accent.b, 0.24)
             : pill.hovered ? Qt.rgba(theme.accent.r, theme.accent.g, theme.accent.b, 0.12)
             : "transparent"
        border.width: 1.5
        border.color: Qt.rgba(theme.accent.r, theme.accent.g, theme.accent.b, pill.hovered ? 0.9 : 0.55)
        opacity: pill.enabled ? 1 : 0.4
        Behavior on color { ColorAnimation { duration: 120 } }
    }

    contentItem: Item {
        opacity: pill.enabled ? 1 : 0.4
        Row {
            id: row
            anchors.centerIn: parent
            spacing: 8
            Glyph {
                visible: pill.glyph !== ""
                text: pill.glyph
                size: 16
                color: theme.accent
                anchors.verticalCenter: parent.verticalCenter
            }
            Label {
                text: pill.text
                textFormat: Text.PlainText
                font.pixelSize: 13
                font.bold: true
                color: theme.foreground
                anchors.verticalCenter: parent.verticalCenter
            }
        }
    }
}
