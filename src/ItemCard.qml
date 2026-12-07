import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

// One wallpaper in a preset's list: its picture and name, how long it
// shows, and, on hover, moving it, showing it now, or taking it out.
Item {
    id: card
    property string wallpaperId: ""
    property int minutes: 20
    property string presetId: ""
    property int slot: 0
    property int itemIndex: 0
    property int itemCount: 1
    property bool nowPlaying: false
    readonly property var info: (backend.wallpapers[card.wallpaperId] || ({ id: card.wallpaperId, name: card.wallpaperId.split("/").pop(), number: "", thumb: "", missing: true }))

    implicitHeight: column.implicitHeight

    HoverHandler { id: hover }

    ColumnLayout {
        id: column
        width: parent.width
        spacing: 6

        Item {
            Layout.fillWidth: true
            Layout.preferredHeight: Math.round(width * 9 / 16)

            WallpaperThumb {
                anchors.fill: parent
                wallpaper: card.info
            }

            Rectangle {
                visible: card.nowPlaying
                anchors.fill: parent
                color: "transparent"
                border.width: 3
                border.color: theme.accent
                radius: theme.radius
            }
            Rectangle {
                visible: card.nowPlaying
                anchors.bottom: parent.bottom
                anchors.left: parent.left
                anchors.margins: 8
                implicitWidth: nowLabel.implicitWidth + 16
                implicitHeight: 22
                radius: theme.radius > 0 ? 11 : 0
                color: theme.accent
                Label {
                    id: nowLabel
                    anchors.centerIn: parent
                    text: qsTr("On now")
                    font.pixelSize: 11
                    font.bold: true
                    color: theme.accentForeground
                }
            }

            // The actions, over the top right of the picture.
            Rectangle {
                anchors.top: parent.top
                anchors.right: parent.right
                anchors.margins: 6
                implicitWidth: actions.implicitWidth + 6
                implicitHeight: actions.implicitHeight + 4
                radius: theme.radius > 0 ? height / 2 : 0
                color: Qt.rgba(0.05, 0.05, 0.06, 0.72)
                opacity: hover.hovered ? 1 : 0
                visible: opacity > 0
                Behavior on opacity { NumberAnimation { duration: 140; easing.type: Easing.OutCubic } }

                Row {
                    id: actions
                    anchors.centerIn: parent
                    spacing: 0
                    IconButton {
                        diameter: 30
                        glyphSize: 16
                        tint: "#ffffff"
                        glyph: Qt.application.layoutDirection === Qt.RightToLeft ? "\u{F0142}" : "\u{F0141}"
                        tip: qsTr("Play earlier")
                        enabled: card.itemIndex > 0
                        onClicked: backend.moveItem(card.presetId, card.slot, card.itemIndex, card.itemIndex - 1)
                    }
                    IconButton {
                        diameter: 30
                        glyphSize: 16
                        tint: "#ffffff"
                        glyph: Qt.application.layoutDirection === Qt.RightToLeft ? "\u{F0141}" : "\u{F0142}"
                        tip: qsTr("Play later")
                        enabled: card.itemIndex < card.itemCount - 1
                        onClicked: backend.moveItem(card.presetId, card.slot, card.itemIndex, card.itemIndex + 1)
                    }
                    IconButton {
                        diameter: 30
                        glyphSize: 16
                        tint: "#ffffff"
                        glyph: "\u{F040A}"
                        tip: qsTr("Show it now for %1").arg(backend.minutesLabel(backend.settings.holdMinutes))
                        enabled: backend.daemonRunning && !card.info.missing
                        onClicked: backend.play(card.wallpaperId, 0)
                    }
                    IconButton {
                        objectName: "removeButton"
                        diameter: 30
                        glyphSize: 16
                        tint: "#ffffff"
                        glyph: "\u{F0156}"
                        tip: qsTr("Take it out of this list")
                        onClicked: backend.removeItem(card.presetId, card.slot, card.itemIndex)
                    }
                }
            }
        }

        Label {
            Layout.fillWidth: true
            text: card.info.missing ? qsTr("%1 (file is gone)").arg(card.info.name) : card.info.name
            textFormat: Text.PlainText
            elide: Text.ElideRight
            font.bold: true
            color: card.info.missing ? (theme.colors.red || theme.foreground) : theme.foreground
        }

        MinutesStepper {
            minutes: card.minutes
            tip: qsTr("How long %1 shows each time").arg(card.info.name)
            onChanged: function(m) { backend.setItemMinutes(card.presetId, card.slot, card.itemIndex, m) }
        }
    }
}
