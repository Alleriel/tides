import QtQuick
import QtQuick.Controls
import QtQuick.Effects
import QtMultimedia

// A wallpaper's picture with its number. Resting on it a moment plays the
// video itself, silently, so a wallpaper can be told apart from the one
// beside it without opening anything.
Item {
    id: thumb
    property var wallpaper: ({})
    property bool showBadge: true
    property bool previewOnHover: true
    property int badgeSize: 12
    readonly property bool hovered: hover.hovered
    implicitWidth: 320
    implicitHeight: Math.round(width * 9 / 16)

    HoverHandler { id: hover }

    Item {
        id: picture
        anchors.fill: parent
        layer.enabled: theme.radius > 0
        layer.effect: MultiEffect {
            maskEnabled: true
            maskSource: mask
            maskThresholdMin: 0.5
            maskSpreadAtMin: 1.0
        }

        Rectangle {
            anchors.fill: parent
            gradient: Gradient {
                GradientStop { position: 0; color: Qt.lighter(theme.colors.lighter_background || theme.background, 1.3) }
                GradientStop { position: 1; color: theme.colors.darker_background || theme.background }
            }
            Glyph {
                anchors.centerIn: parent
                visible: image.status !== Image.Ready
                text: thumb.wallpaper.missing ? "\u{F0028}" : "\u{F078D}"
                size: Math.max(16, Math.round(parent.height / 5))
                color: theme.colors.muted || theme.foreground
            }
        }

        Image {
            id: image
            anchors.fill: parent
            source: thumb.wallpaper.thumb || ""
            fillMode: Image.PreserveAspectCrop
            asynchronous: true
            cache: true
            sourceSize.width: 480
        }

        // The video only exists while something is resting on it, so the
        // window opens at once and a grid of cards plays nothing.
        Loader {
            id: preview
            objectName: "preview"
            anchors.fill: parent
            active: false
            sourceComponent: Item {
                readonly property alias player: player
                MediaPlayer {
                    id: player
                    source: thumb.wallpaper.video || ""
                    loops: MediaPlayer.Infinite
                    videoOutput: output
                    Component.onCompleted: play()
                }
                VideoOutput {
                    id: output
                    anchors.fill: parent
                    fillMode: VideoOutput.PreserveAspectCrop
                    opacity: player.playbackState === MediaPlayer.PlayingState && player.position > 0 ? 1 : 0
                    Behavior on opacity { NumberAnimation { duration: 180; easing.type: Easing.OutCubic } }
                }
            }
        }

        Timer {
            interval: 650
            running: thumb.previewOnHover && hover.hovered && !!thumb.wallpaper.video
            onTriggered: preview.active = true
        }
        Connections {
            target: hover
            function onHoveredChanged() { if (!hover.hovered) preview.active = false }
        }
    }

    Rectangle {
        id: mask
        anchors.fill: parent
        radius: theme.radius
        visible: false
        layer.enabled: true
    }

    NumberBadge {
        anchors.left: parent.left
        anchors.top: parent.top
        anchors.margins: Math.max(6, Math.round(thumb.height / 18))
        number: thumb.showBadge ? (thumb.wallpaper.number || "") : ""
        size: thumb.badgeSize
    }
}
