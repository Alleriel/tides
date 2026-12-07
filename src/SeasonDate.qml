import QtQuick
import QtQuick.Controls
import QtQuick.Controls.Material
import QtQuick.Layouts

// One end of a season: a month and a day, or a day around Thanksgiving
// (which moves every year). Its value is the token config.json keeps:
// "11-27", "thanksgiving", "thanksgiving+1".
RowLayout {
    id: picker
    property string token: "01-01"
    signal picked(string token)
    spacing: 6

    readonly property bool holiday: token.indexOf("thanksgiving") === 0
    readonly property int month: holiday ? 12 : Math.max(0, parseInt(token.split("-")[0], 10) - 1)
    readonly property int day: holiday ? 0 : Math.max(1, parseInt(token.split("-")[1], 10))
    readonly property int offset: holiday && token.length > 12 ? parseInt(token.substring(12), 10) : 0
    readonly property var offsets: [-7, -3, -2, -1, 0, 1, 2, 3, 7]
    readonly property var monthNames: {
        let names = []
        for (let m = 0; m < 12; ++m) names.push(Qt.locale().standaloneMonthName(m, Locale.LongFormat))
        names.push(qsTr("Thanksgiving"))
        return names
    }

    function daysIn(m) { return [31, 29, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31][m] }
    function pad(n) { return (n < 10 ? "0" : "") + n }
    function offsetLabel(o) {
        if (o === 0) return qsTr("On the day")
        if (o === 1) return qsTr("The day after")
        if (o === -1) return qsTr("The day before")
        if (o === 7) return qsTr("A week after")
        if (o === -7) return qsTr("A week before")
        return o > 0 ? qsTr("%1 days after").arg(o) : qsTr("%1 days before").arg(-o)
    }

    ComboBox {
        id: monthBox
        objectName: "monthBox"
        Layout.preferredWidth: 150
        Material.roundedScale: theme.radius
        model: picker.monthNames
        currentIndex: picker.month
        onActivated: function(index) {
            if (index === 12) picker.picked("thanksgiving")
            else picker.picked(picker.pad(index + 1) + "-" + picker.pad(Math.min(picker.day || 1, picker.daysIn(index))))
        }
    }
    ComboBox {
        id: dayBox
        objectName: "dayBox"
        Layout.preferredWidth: picker.holiday ? 160 : 76
        Material.roundedScale: theme.radius
        model: {
            let out = []
            if (picker.holiday) {
                for (let i = 0; i < picker.offsets.length; ++i) out.push(picker.offsetLabel(picker.offsets[i]))
            } else {
                for (let d = 1; d <= picker.daysIn(picker.month); ++d) out.push(Qt.locale().toString(d))
            }
            return out
        }
        currentIndex: picker.holiday ? picker.offsets.indexOf(picker.offset) : picker.day - 1
        onActivated: function(index) {
            if (picker.holiday) {
                let o = picker.offsets[index]
                picker.picked(o === 0 ? "thanksgiving" : "thanksgiving" + (o > 0 ? "+" : "") + o)
            } else {
                picker.picked(picker.pad(picker.month + 1) + "-" + picker.pad(index + 1))
            }
        }
    }
}
