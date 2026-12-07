import QtQuick
import QtQuick.Controls
import QtQuick.Controls.Material
import QtQuick.Layouts

// What is on the desktop now, the controls for it, which presets the
// rotation draws from, today's parts of the day and what comes next.
Item {
    id: page
    signal openPreset(string id)

    readonly property var st: backend.status
    readonly property string stateName: st.state || ""
    readonly property var showing: st.showing || ({})
    readonly property var shown: showing.id ? (backend.wallpapers[page.showing.id] || ({ id: page.showing.id, name: page.showing.id.split("/").pop(), number: "", thumb: "", missing: true }))
                                            : ({ name: showing.name || "", number: "", thumb: showing.thumb ? "file://" + showing.thumb : "" })
    readonly property bool holding: stateName === "holding" || stateName === "still"
    readonly property date endsAt: new Date(holding ? (st.hold ? st.hold.until : "") : (st.current ? st.current.endsAt : ""))
    readonly property date startedAt: new Date(st.current ? st.current.startedAt : "")
    readonly property real minutesLeft: isNaN(endsAt.getTime()) ? -1 : Math.max(0, Math.ceil((endsAt.getTime() - backend.now.getTime()) / 60000))
    readonly property real progress: {
        if (holding || isNaN(endsAt.getTime()) || isNaN(startedAt.getTime())) return 0
        let total = endsAt.getTime() - startedAt.getTime()
        return total > 0 ? Math.min(1, Math.max(0, (backend.now.getTime() - startedAt.getTime()) / total)) : 0
    }
    readonly property var slotNames: [qsTr("Day"), qsTr("Sunrise"), qsTr("Sunset"), qsTr("Night")]
    readonly property var slotGlyphs: ["\u{F0599}", "\u{F059C}", "\u{F059B}", "\u{F0594}"]
    readonly property int timeSlot: ["allday", "sunrise", "sunset", "night"].indexOf(st.timeSlot || "allday")
    readonly property var sun: backend.sun

    function headline() {
        switch (stateName) {
        case "paused": return qsTr("Paused")
        case "holding": return st.hold && st.hold.reason === "picked" ? qsTr("Picked by you") : qsTr("Kept for now")
        case "still": return qsTr("A still picture is up")
        case "gaming": return qsTr("Waiting for your game to close")
        case "empty": return qsTr("Nothing to play")
        default: return qsTr("Now showing")
        }
    }

    function detail() {
        switch (stateName) {
        case "paused": return qsTr("The rotation is paused. Press play to carry on.")
        case "holding": return qsTr("Back to the rotation at %1").arg(backend.clockTime(st.hold.until))
        case "still": return qsTr("The rotation waits until a moving wallpaper is picked, or you press play.")
        case "gaming": return qsTr("Tides doesn't change the desktop while a game runs.")
        case "empty": return qsTr("This preset has no wallpapers for now. Add some, or choose another preset.")
        default:
            return page.minutesLeft >= 0 ? qsTr("%1 left").arg(backend.minutesLabel(page.minutesLeft)) : ""
        }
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
            y: 28
            width: parent.width - 64
            spacing: 26

            // ---- Hero: the picture, what it is, the controls. Side by side,
            // or the words under the picture when the window is narrow (a
            // tiled window can be much narrower than the minimum asked for).
            GridLayout {
                id: hero
                Layout.fillWidth: true
                columns: column.width >= 760 ? 2 : 1
                columnSpacing: 28
                rowSpacing: 18

                WallpaperThumb {
                    objectName: "heroThumb"
                    Layout.preferredWidth: hero.columns > 1 ? Math.min(480, Math.max(300, column.width * 0.46)) : Math.min(480, column.width)
                    Layout.preferredHeight: Math.round(Layout.preferredWidth * 9 / 16)
                    wallpaper: page.shown
                    badgeSize: 15
                }

                ColumnLayout {
                    Layout.fillWidth: true
                    Layout.alignment: Qt.AlignVCenter
                    spacing: 10

                    Label {
                        text: page.headline().toUpperCase()
                        font.pixelSize: 12
                        font.letterSpacing: 1.5
                        font.bold: true
                        color: page.stateName === "playing" ? theme.accent : (theme.colors.yellow || theme.accent)
                    }
                    Label {
                        objectName: "heroName"
                        Layout.fillWidth: true
                        text: page.shown.name || qsTr("Nothing yet")
                        font.pixelSize: 30
                        font.bold: true
                        wrapMode: Text.Wrap
                        maximumLineCount: 2
                        elide: Text.ElideRight
                    }

                    // Where it came from: the preset and the part of the day.
                    Flow {
                        Layout.fillWidth: true
                        spacing: 8
                        Chip {
                            visible: !!page.st.preset
                            text: page.st.preset ? (page.st.preset.icon + "  " + page.st.preset.name) : ""
                            tip: page.st.mode === "auto" ? qsTr("Chosen by the season") : qsTr("Chosen by you")
                            onClicked: if (page.st.preset) page.openPreset(page.st.preset.id)
                        }
                        Chip {
                            glyph: page.slotGlyphs[Math.max(0, page.timeSlot)]
                            text: page.st.borrowedFrom
                                  ? qsTr("%1 · from %2").arg(page.slotNames[Math.max(0, page.timeSlot)]).arg(page.st.borrowedFrom.icon + " " + page.st.borrowedFrom.name)
                                  : page.slotNames[Math.max(0, page.timeSlot)]
                            tip: page.st.borrowedFrom ? qsTr("This preset has none of its own for now, so these are borrowed")
                               : page.st.slot !== page.st.timeSlot && page.timeSlot > 0
                                 ? qsTr("This preset has no %1 wallpapers, so its day list plays").arg(page.slotNames[page.timeSlot].toLowerCase())
                                 : qsTr("The part of the day it is")
                        }
                    }

                    Label {
                        Layout.fillWidth: true
                        text: page.detail()
                        wrapMode: Text.Wrap
                        color: theme.colors.dark_foreground || theme.foreground
                    }

                    ProgressBar {
                        Layout.fillWidth: true
                        visible: page.stateName === "playing"
                        value: page.progress
                        Material.accent: theme.accent
                    }

                    Flow {
                        Layout.fillWidth: true
                        Layout.topMargin: 4
                        spacing: 6

                        IconButton {
                            objectName: "previousButton"
                            glyph: "\u{F04AE}"
                            tip: qsTr("Previous wallpaper (P)")
                            enabled: backend.daemonRunning
                            onClicked: backend.previous()
                        }
                        IconButton {
                            objectName: "pauseButton"
                            diameter: 52
                            glyphSize: 26
                            filled: true
                            glyph: page.stateName === "paused" || page.holding ? "\u{F040A}" : "\u{F03E4}"
                            tip: page.stateName === "paused" ? qsTr("Carry on (Space)")
                               : page.holding ? qsTr("Back to the rotation now (Space)")
                               : qsTr("Pause the rotation (Space)")
                            enabled: backend.daemonRunning
                            onClicked: backend.togglePause()
                        }
                        IconButton {
                            objectName: "nextButton"
                            glyph: "\u{F04AD}"
                            tip: qsTr("Next wallpaper (N)")
                            enabled: backend.daemonRunning
                            onClicked: backend.next()
                        }
                        Item { width: 4; height: 52 }
                        // Centred on the round buttons' row, and onto a row of
                        // its own when they don't fit side by side.
                        Item {
                            width: keepButton.implicitWidth
                            height: 52
                            PillButton {
                                id: keepButton
                                objectName: "keepButton"
                                anchors.verticalCenter: parent.verticalCenter
                                enabled: backend.daemonRunning
                                glyph: "\u{F0403}"
                                text: page.stateName === "holding" ? qsTr("Keep %1 longer").arg(backend.minutesLabel(backend.settings.holdMinutes))
                                                                   : qsTr("Keep this for %1").arg(backend.minutesLabel(backend.settings.holdMinutes))
                                tip: qsTr("Stay on this wallpaper, then go back to the rotation (K)")
                                onClicked: backend.keep(0)
                            }
                        }
                    }
                }
            }

            // ---- Which presets the rotation plays from.
            ColumnLayout {
                Layout.fillWidth: true
                spacing: 10
                SectionTitle { text: qsTr("Plays from") }
                Flow {
                    objectName: "modeChips"
                    Layout.fillWidth: true
                    spacing: 8
                    Chip {
                        glyph: "\u{F09D3}"
                        text: qsTr("The season")
                        checked: page.st.mode === "auto"
                        tip: qsTr("Follows the calendar: each preset plays in its own season")
                        onClicked: backend.setMode("auto")
                    }
                    Repeater {
                        model: backend.presets
                        delegate: Chip {
                            required property var modelData
                            text: modelData.icon + "  " + modelData.name
                            checked: page.st.mode === modelData.id
                            tip: qsTr("Play only %1 until you choose again").arg(modelData.name)
                            onClicked: backend.setMode(modelData.id)
                        }
                    }
                }
            }

            // ---- Today.
            ColumnLayout {
                Layout.fillWidth: true
                spacing: 8
                RowLayout {
                    Layout.fillWidth: true
                    SectionTitle { text: page.sun.place ? qsTr("Today in %1").arg(page.sun.place) : qsTr("Today") }
                    Item { Layout.fillWidth: true }
                    Glyph { text: "\u{F059C}"; size: 15; color: theme.colors.orange || theme.foreground }
                    Label { text: page.sun.sunrise; color: theme.colors.dark_foreground || theme.foreground }
                    Item { implicitWidth: 12 }
                    Glyph { text: "\u{F059B}"; size: 15; color: theme.colors.magenta || theme.foreground }
                    Label { text: page.sun.sunset; color: theme.colors.dark_foreground || theme.foreground }
                }
                DayLine {
                    Layout.fillWidth: true
                    day: page.sun.day
                    nowMinute: backend.now.getHours() * 60 + backend.now.getMinutes()
                }
            }

            // ---- What comes next: the whole list that is playing. Those
            // already lined up carry their times; in a shuffled list the
            // rest come in the next round, in an order not dealt yet.
            ColumnLayout {
                id: upNextSection
                Layout.fillWidth: true
                spacing: 10
                readonly property var lined: page.st.next || []
                readonly property var rest: page.st.later || []
                visible: lined.length + rest.length > 0
                SectionTitle { text: qsTr("Coming up") }
                GridLayout {
                    id: upNextGrid
                    objectName: "upNextGrid"
                    Layout.fillWidth: true
                    // As many as fit, up to four.
                    columns: Math.max(1, Math.min(4, Math.floor((column.width + 16) / (190 + 16))))
                    columnSpacing: 16
                    rowSpacing: 18
                    Repeater {
                        model: upNextSection.lined.map(function(n) { return { id: n.id, at: n.at || "", round: false } })
                               .concat(upNextSection.rest.map(function(n) { return { id: n.id, at: "", round: true } }))
                        delegate: ColumnLayout {
                            id: upNext
                            required property var modelData
                            readonly property var info: (backend.wallpapers[upNext.modelData.id] || ({ id: upNext.modelData.id, name: upNext.modelData.id.split("/").pop(), number: "", thumb: "", missing: true }))
                            // From the page column, whose width is set from outside: a
                            // width taken from the grid itself fed back into the grid's
                            // own size and froze the window once it was narrower.
                            Layout.preferredWidth: Math.floor((column.width - (upNextGrid.columns - 1) * upNextGrid.columnSpacing) / upNextGrid.columns)
                            Layout.minimumWidth: 0
                            Layout.maximumWidth: Layout.preferredWidth
                            Layout.alignment: Qt.AlignTop
                            spacing: 6
                            WallpaperThumb {
                                Layout.fillWidth: true
                                Layout.preferredHeight: Math.round(width * 9 / 16)
                                wallpaper: upNext.info
                            }
                            Label {
                                Layout.fillWidth: true
                                text: upNext.info.name
                                elide: Text.ElideRight
                                font.bold: true
                            }
                            Label {
                                Layout.fillWidth: true
                                elide: Text.ElideRight
                                text: upNext.modelData.round ? qsTr("Next shuffle")
                                      : upNext.modelData.at ? backend.clockTime(upNext.modelData.at)
                                      : qsTr("Later")
                                color: theme.colors.dark_foreground || theme.foreground
                                font.pixelSize: 12
                            }
                        }
                    }
                }
            }
        }
    }
}
