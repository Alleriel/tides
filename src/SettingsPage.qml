import QtQuick
import QtQuick.Controls
import QtQuick.Controls.Material
import QtQuick.Layouts

// The few things that apply to every preset: where the sun is, when the
// parts of the day begin, how long a hand-picked wallpaper stays, games.
Item {
    id: page
    readonly property var s: backend.settings
    readonly property var sun: backend.sun

    component Group: Rectangle {
        default property alias content: inner.data
        property string title: ""
        Layout.fillWidth: true
        implicitHeight: inner.implicitHeight + 40
        radius: theme.radius
        color: theme.colors.lighter_background || theme.background
        ColumnLayout {
            id: inner
            x: 20
            y: 20
            width: parent.width - 40
            spacing: 12
        }
    }
    component Hint: Label {
        Layout.fillWidth: true
        wrapMode: Text.Wrap
        font.pixelSize: 12
        color: theme.colors.dark_foreground || theme.foreground
    }

    Flickable {
        anchors.fill: parent
        contentHeight: column.implicitHeight + 64
        clip: true
        boundsBehavior: Flickable.StopAtBounds
        ScrollBar.vertical: ScrollBar {}

        ColumnLayout {
            id: column
            x: 32
            y: 24
            width: Math.min(parent.width - 64, 760)
            spacing: 18

            Label {
                text: qsTr("Settings")
                font.pixelSize: 28
                font.bold: true
            }

            Group {
                SectionTitle { text: qsTr("Where you are") }
                Hint { text: qsTr("Sunrise and sunset are worked out for this place, on this computer.") }
                GridLayout {
                    columns: 3
                    columnSpacing: 12
                    rowSpacing: 4
                    TextField {
                        id: placeField
                        objectName: "placeField"
                        Layout.preferredWidth: 220
                        placeholderText: qsTr("Place name")
                        text: page.s.placeName || ""
                        Material.roundedScale: theme.radius
                        onEditingFinished: if (text !== page.s.placeName) backend.setSetting("placeName", text)
                    }
                    TextField {
                        id: latField
                        Layout.preferredWidth: 130
                        placeholderText: qsTr("Latitude")
                        text: Number(page.s.latitude).toFixed(4)
                        validator: DoubleValidator { bottom: -90; top: 90; notation: DoubleValidator.StandardNotation; locale: "C" }
                        Material.roundedScale: theme.radius
                        onEditingFinished: backend.setSetting("latitude", Number(text))
                    }
                    TextField {
                        id: lonField
                        Layout.preferredWidth: 130
                        placeholderText: qsTr("Longitude")
                        text: Number(page.s.longitude).toFixed(4)
                        validator: DoubleValidator { bottom: -180; top: 180; notation: DoubleValidator.StandardNotation; locale: "C" }
                        Material.roundedScale: theme.radius
                        onEditingFinished: backend.setSetting("longitude", Number(text))
                    }
                }
                Label {
                    text: page.sun.polarDay ? qsTr("The sun doesn't set today.")
                        : page.sun.polarNight ? qsTr("The sun doesn't rise today.")
                        : qsTr("Today the sun rises at %1 and sets at %2.").arg(page.sun.sunrise).arg(page.sun.sunset)
                }
            }

            Group {
                SectionTitle { text: qsTr("Parts of the day") }
                Hint { text: qsTr("When a preset's sunrise, sunset and night lists take over from its day list.") }
                GridLayout {
                    columns: 2
                    columnSpacing: 16
                    rowSpacing: 6
                    Label { text: qsTr("Sunrise starts before sunrise by") }
                    MinutesStepper {
                        minutes: page.s.sunriseBefore
                        onChanged: function(m) { backend.setSetting("sunriseBefore", m) }
                    }
                    Label { text: qsTr("…and lasts after sunrise for") }
                    MinutesStepper {
                        minutes: page.s.sunriseAfter
                        onChanged: function(m) { backend.setSetting("sunriseAfter", m) }
                    }
                    Label { text: qsTr("Sunset starts before sunset by") }
                    MinutesStepper {
                        minutes: page.s.sunsetBefore
                        onChanged: function(m) { backend.setSetting("sunsetBefore", m) }
                    }
                    Label { text: qsTr("…and lasts after sunset for") }
                    MinutesStepper {
                        minutes: page.s.sunsetAfter
                        onChanged: function(m) { backend.setSetting("sunsetAfter", m) }
                    }
                    Label { text: qsTr("Night begins at") }
                    ComboBox {
                        objectName: "nightBox"
                        Layout.preferredWidth: 140
                        Material.roundedScale: theme.radius
                        readonly property var times: ["19:00", "20:00", "21:00", "21:30", "22:00", "22:30", "23:00", "23:30", "00:00", "01:00"]
                        model: times.map(function(t) { return backend.timeLabel(t) })
                        currentIndex: Math.max(0, times.indexOf(page.s.nightStart))
                        onActivated: function(index) { backend.setSetting("nightStart", times[index]) }
                    }
                }
                Hint { text: qsTr("Night never begins before sunset is over.") }
                Label {
                    Layout.topMargin: 8
                    Layout.fillWidth: true
                    wrapMode: Text.Wrap
                    text: qsTr("When a preset has no sunrise, sunset or night wallpapers:")
                }
                ComboBox {
                    objectName: "borrowBox"
                    Layout.preferredWidth: 340
                    Material.roundedScale: theme.radius
                    textRole: "label"
                    model: [{ label: qsTr("Keep playing its day list"), id: "" }].concat(
                        backend.presets.map(function(p) { return { label: qsTr("Borrow them from %1").arg(p.icon + " " + p.name), id: p.id } }))
                    currentIndex: {
                        const list = backend.presets
                        for (let i = 0; i < list.length; ++i) if (list[i].id === page.s.borrowTimesFrom) return i + 1
                        return 0
                    }
                    onActivated: function(index) { backend.setSetting("borrowTimesFrom", index === 0 ? "" : backend.presets[index - 1].id) }
                }
                Hint { text: qsTr("Borrowing lets, say, one preset's sunsets play at sunset in every season.") }
                DayLine {
                    Layout.fillWidth: true
                    Layout.topMargin: 6
                    day: page.sun.day
                    nowMinute: backend.now.getHours() * 60 + backend.now.getMinutes()
                }
            }

            Group {
                SectionTitle { text: qsTr("Wallpapers you pick yourself") }
                Hint { text: qsTr("Pick one in the background picker (double-click the desktop) or here, and it stays for this long before the rotation carries on.") }
                RowLayout {
                    spacing: 12
                    Label { text: qsTr("Keep it for") }
                    MinutesStepper {
                        objectName: "holdStepper"
                        minutes: page.s.holdMinutes
                        onChanged: function(m) { backend.setSetting("holdMinutes", m) }
                    }
                }
                RowLayout {
                    spacing: 8
                    Switch {
                        objectName: "holdStillsSwitch"
                        checked: !!page.s.holdStills
                        onToggled: backend.setSetting("holdStills", checked)
                    }
                    Label {
                        Layout.fillWidth: true
                        wrapMode: Text.Wrap
                        text: page.s.holdStills ? qsTr("A still picture also goes after that time")
                                                : qsTr("A still picture stays until you pick a moving one or press play")
                    }
                }
            }

            Group {
                SectionTitle { text: qsTr("The seasons") }
                RowLayout {
                    spacing: 12
                    Label { text: qsTr("When no preset is in season, play") }
                    ComboBox {
                        objectName: "fallbackBox"
                        Layout.preferredWidth: 220
                        Material.roundedScale: theme.radius
                        textRole: "label"
                        model: backend.presets.map(function(p) { return { label: p.icon + "  " + p.name, id: p.id } })
                        currentIndex: {
                            let list = backend.presets
                            for (let i = 0; i < list.length; ++i) if (list[i].id === page.s.fallbackPreset) return i
                            return 0
                        }
                        onActivated: function(index) { backend.setSetting("fallbackPreset", backend.presets[index].id) }
                    }
                }
                Hint { text: qsTr("Each preset's own season is set on its page. Where two seasons overlap, the shorter one plays.") }
            }

            Group {
                SectionTitle { text: qsTr("Games") }
                RowLayout {
                    spacing: 8
                    Switch {
                        objectName: "gamingSwitch"
                        checked: !!page.s.pauseWhileGaming
                        onToggled: backend.setSetting("pauseWhileGaming", checked)
                    }
                    Label {
                        Layout.fillWidth: true
                        wrapMode: Text.Wrap
                        text: qsTr("Don't change the wallpaper while World of Warcraft or a Steam game is running")
                    }
                }
                Hint { text: qsTr("A change you ask for yourself still happens.") }
            }

            Group {
                SectionTitle { text: qsTr("The rotation") }
                RowLayout {
                    spacing: 10
                    Rectangle {
                        implicitWidth: 10
                        implicitHeight: 10
                        radius: 5
                        color: backend.daemonRunning ? (theme.colors.green || "#81c390") : (theme.colors.red || "#f47b76")
                    }
                    Label {
                        Layout.fillWidth: true
                        text: backend.daemonRunning ? qsTr("Running in the background, and starts with the desktop.")
                                                    : qsTr("Not running: nothing changes until it starts.")
                    }
                    Button {
                        visible: !backend.daemonRunning
                        text: qsTr("Start it")
                        Material.roundedScale: theme.radius
                        onClicked: backend.startDaemon()
                    }
                }
                Hint { text: qsTr("The bar button (the waves) has the same controls, and `tides` on the command line too.") }
            }
        }
    }
}
