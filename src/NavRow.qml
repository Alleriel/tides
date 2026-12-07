import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

// A row in the sidebar: an icon (a glyph or a preset's emoji), a name, a
// quiet caption, and a dot when it is the one playing.
AbstractButton {
    id: row
    property string glyph: ""
    property string emoji: ""
    property string caption: ""
    property bool selected: false
    property bool live: false
    Layout.fillWidth: true
    implicitHeight: caption !== "" ? 50 : 40
    hoverEnabled: true
    focusPolicy: Qt.NoFocus

    background: Rectangle {
        radius: Math.min(6, theme.radius)
        color: row.selected ? (theme.colors.selection || Qt.rgba(theme.accent.r, theme.accent.g, theme.accent.b, 0.2))
             : row.hovered ? Qt.rgba(theme.foreground.r, theme.foreground.g, theme.foreground.b, 0.07)
             : "transparent"
        Rectangle {
            visible: row.selected
            width: 3
            height: parent.height - 14
            anchors.verticalCenter: parent.verticalCenter
            anchors.left: parent.left
            radius: 1.5
            color: theme.accent
        }
    }

    contentItem: RowLayout {
        spacing: 12
        Item {
            Layout.leftMargin: 8
            implicitWidth: 26
            implicitHeight: 26
            Glyph {
                anchors.centerIn: parent
                visible: row.glyph !== ""
                text: row.glyph
                size: 19
                color: row.selected ? theme.accent : theme.foreground
            }
            Label {
                anchors.centerIn: parent
                visible: row.emoji !== ""
                text: row.emoji
                textFormat: Text.PlainText
                font.family: "Noto Color Emoji"
                font.pixelSize: 19
            }
        }
        ColumnLayout {
            Layout.fillWidth: true
            spacing: 1
            Label {
                Layout.fillWidth: true
                text: row.text
                textFormat: Text.PlainText
                elide: Text.ElideRight
                font.pixelSize: 14
                font.bold: row.selected
            }
            Label {
                Layout.fillWidth: true
                visible: row.caption !== ""
                text: row.caption
                textFormat: Text.PlainText
                elide: Text.ElideRight
                font.pixelSize: 11
                color: theme.colors.dark_foreground || theme.foreground
            }
        }
        Rectangle {
            visible: row.live
            Layout.rightMargin: 8
            implicitWidth: 8
            implicitHeight: 8
            radius: 4
            color: theme.colors.green || theme.accent
            ToolTip.visible: liveHover.hovered
            ToolTip.text: qsTr("Playing now")
            HoverHandler { id: liveHover }
        }
    }
}
