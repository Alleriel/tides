import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

// A small grid of icons for a preset: islands, sea life, seasons, home.
Popup {
    id: popup
    signal chosen(string emoji)
    padding: 12
    modal: false
    focus: true

    readonly property var emojis: [
        "🌺", "🌴", "🏝️", "🌊", "🐠", "🐢", "🐬", "🐳", "🐙", "🦈", "🐚", "🌋",
        "🌅", "🌄", "🌇", "🌙", "⭐", "✨", "🌈", "☀️", "🌧️", "❄️", "⛄", "🏔️",
        "🎄", "🎅", "🎁", "🕯️", "🔔", "🦌", "🍪", "☕", "🫖", "🧣", "🎆", "🏰",
        "🍂", "🍁", "🎃", "🥧", "🌻", "🌾", "🍎", "🌸", "🌷", "🌼", "🍀", "🦋",
        "🏡", "⛪", "🎠", "🎡", "⛵", "❤️", "💝", "💐", "🐶", "🦊", "🐰", "🧸"
    ]

    background: Rectangle {
        color: theme.colors.lighter_background || theme.background
        border.color: theme.colors.selection || theme.accent
        radius: theme.radius
    }

    GridLayout {
        columns: 12
        rowSpacing: 2
        columnSpacing: 2
        LayoutMirroring.enabled: Qt.application.layoutDirection === Qt.RightToLeft
        LayoutMirroring.childrenInherit: true

        Repeater {
            model: popup.emojis
            delegate: AbstractButton {
                id: cell
                required property string modelData
                implicitWidth: 36
                implicitHeight: 36
                hoverEnabled: true
                focusPolicy: Qt.NoFocus
                background: Rectangle {
                    radius: Math.min(4, theme.radius)
                    color: cell.hovered ? Qt.rgba(theme.foreground.r, theme.foreground.g, theme.foreground.b, 0.14) : "transparent"
                }
                contentItem: Label {
                    text: cell.modelData
                    textFormat: Text.PlainText
                    font.family: "Noto Color Emoji"
                    font.pixelSize: 20
                    horizontalAlignment: Text.AlignHCenter
                    verticalAlignment: Text.AlignVCenter
                }
                onClicked: {
                    popup.chosen(cell.modelData)
                    popup.close()
                }
            }
        }
    }
}
