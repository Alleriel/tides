import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

// Today from midnight to midnight, coloured by which list plays when:
// night, sunrise, day, sunset. A marker stands at now.
Item {
    id: line
    property var day: []          // [{startMinute, endMinute, slot}]
    property int nowMinute: 0
    property int barHeight: 14
    implicitHeight: barHeight + 44

    readonly property var slotColors: [
        theme.colors.yellow || "#e6c77c",
        theme.colors.orange || "#e49f76",
        theme.colors.magenta || "#d487c1",
        Qt.darker(theme.colors.blue || "#84a1f0", 1.6)
    ]
    readonly property var slotGlyphs: ["\u{F0599}", "\u{F059C}", "\u{F059B}", "\u{F0594}"]

    function xFor(minute) { return Math.round(bar.width * minute / 1440) }

    Item {
        id: bar
        anchors.left: parent.left
        anchors.right: parent.right
        y: 20
        height: line.barHeight

        Repeater {
            model: line.day
            delegate: Rectangle {
                required property var modelData
                x: line.xFor(modelData.startMinute)
                width: Math.max(1, line.xFor(modelData.endMinute) - x)
                height: bar.height
                color: line.slotColors[modelData.slot]
                opacity: modelData.slot === 0 ? 0.75 : 0.95
                radius: Math.min(3, theme.radius)

                Glyph {
                    visible: parent.width > 34 && modelData.slot !== 0
                    anchors.centerIn: parent
                    text: line.slotGlyphs[modelData.slot]
                    size: 11
                    color: modelData.slot === 3 ? "#f1ecff" : "#1d140a"
                }
            }
        }

        // Now.
        Rectangle {
            x: line.xFor(line.nowMinute) - 1
            y: -5
            width: 3
            height: bar.height + 10
            radius: 1.5
            color: theme.foreground
        }
    }

    Label {
        x: Math.min(Math.max(0, line.xFor(line.nowMinute) - width / 2), line.width - width)
        y: 0
        text: qsTr("Now")
        font.pixelSize: 11
        font.bold: true
        color: theme.foreground
    }

    // The times each part begins, under the bar, skipping any that would
    // crowd the one before.
    Repeater {
        model: line.day
        delegate: Label {
            required property var modelData
            required property int index
            visible: index > 0 && (index === 0 || line.xFor(modelData.startMinute) - line.xFor(line.day[index - 1].startMinute) > 38)
            x: Math.min(Math.max(0, line.xFor(modelData.startMinute) - width / 2), line.width - width)
            y: bar.y + bar.height + 6
            text: modelData.label
            font.pixelSize: 11
            color: theme.colors.dark_foreground || theme.foreground
        }
    }
}
