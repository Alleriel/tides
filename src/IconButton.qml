import QtQuick
import QtQuick.Controls

// A round icon button that names itself on hover.
AbstractButton {
    id: control
    property string glyph: ""
    property string tip: ""
    property int glyphSize: 18
    property color tint: theme.foreground
    property bool filled: false
    property int diameter: 36

    implicitWidth: diameter
    implicitHeight: diameter
    focusPolicy: Qt.NoFocus
    hoverEnabled: true

    ToolTip.visible: hovered && tip !== ""
    ToolTip.text: tip
    ToolTip.delay: 400

    background: Rectangle {
        radius: width / 2
        color: control.filled ? theme.accent
             : control.down ? Qt.rgba(control.tint.r, control.tint.g, control.tint.b, 0.22)
             : control.hovered ? Qt.rgba(control.tint.r, control.tint.g, control.tint.b, 0.12)
             : "transparent"
        opacity: control.enabled ? 1 : 0.4
        Behavior on color { ColorAnimation { duration: 120 } }
    }

    contentItem: Glyph {
        text: control.glyph
        size: control.glyphSize
        color: control.filled ? theme.accentForeground : control.tint
        opacity: control.enabled ? 1 : 0.4
    }
}
