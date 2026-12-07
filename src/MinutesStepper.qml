import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

// How long something shows: minus and plus step through sensible lengths
// (5, 10, 15, 20, 30 min, 1 h…), the scroll wheel does the same.
RowLayout {
    id: stepper
    property int minutes: 20
    property string tip: qsTr("How long it shows")
    signal changed(int minutes)
    spacing: 2

    readonly property var steps: [1, 2, 3, 5, 10, 15, 20, 25, 30, 40, 45, 60, 75, 90, 120, 150, 180, 240, 300, 360, 480, 720, 1440]

    function step(direction) {
        var i
        if (direction > 0) {
            for (i = 0; i < steps.length; ++i) if (steps[i] > minutes) return steps[i]
            return steps[steps.length - 1]
        }
        for (i = steps.length - 1; i >= 0; --i) if (steps[i] < minutes) return steps[i]
        return steps[0]
    }

    IconButton {
        objectName: "minutesDown"
        diameter: 28
        glyphSize: 15
        glyph: "\u{F0374}"
        tip: qsTr("Shorter")
        enabled: stepper.minutes > stepper.steps[0]
        onClicked: stepper.changed(stepper.step(-1))
    }
    Label {
        objectName: "minutesLabel"
        Layout.minimumWidth: 58
        horizontalAlignment: Text.AlignHCenter
        text: backend.minutesLabel(stepper.minutes)
        font.bold: true
        font.pixelSize: 13

        MouseArea {
            id: wheelArea
            anchors.fill: parent
            hoverEnabled: true
            acceptedButtons: Qt.NoButton
            onWheel: function(wheel) {
                if (wheel.angleDelta.y !== 0) stepper.changed(stepper.step(wheel.angleDelta.y > 0 ? 1 : -1))
            }
        }
        ToolTip.visible: wheelArea.containsMouse
        ToolTip.delay: 500
        ToolTip.text: stepper.tip
    }
    IconButton {
        objectName: "minutesUp"
        diameter: 28
        glyphSize: 15
        glyph: "\u{F0415}"
        tip: qsTr("Longer")
        enabled: stepper.minutes < stepper.steps[stepper.steps.length - 1]
        onClicked: stepper.changed(stepper.step(1))
    }
}
