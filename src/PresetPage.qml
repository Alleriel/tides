import QtQuick
import QtQuick.Controls
import QtQuick.Controls.Material
import QtQuick.Layouts

// One preset: its name and icon, when it plays by itself, and its four
// lists (all day, sunrise, sunset, night) with how long each wallpaper shows.
Item {
    id: page
    property string presetId: ""
    property int slot: 0
    signal addRequested(string presetId, int slot, string listName, var already)
    signal deleteRequested(string presetId, string name)
    signal duplicated(string newId)

    readonly property var p: backend.presets.find(function(x) { return x.id === page.presetId }) || ({})
    readonly property var items: p.lists ? p.lists[slot] : []
    readonly property bool playingNow: !!backend.status.preset && backend.status.preset.id === presetId
    readonly property bool chosen: backend.status.mode === presetId
    readonly property var slotNames: [qsTr("All day"), qsTr("Sunrise"), qsTr("Sunset"), qsTr("Night")]
    readonly property var slotGlyphs: ["\u{F0599}", "\u{F059C}", "\u{F059B}", "\u{F0594}"]
    readonly property var sun: backend.sun

    function slotWindow(s) {
        let day = sun.day || []
        for (let i = 0; i < day.length; ++i)
            if (day[i].slot === s && day[i].startMinute > 0) {
                let next = i + 1 < day.length ? day[i + 1].label : day[0].label
                return { from: day[i].label, to: next }
            }
        for (i = 0; i < day.length; ++i)
            if (day[i].slot === s) return { from: day[i].label, to: i + 1 < day.length ? day[i + 1].label : "" }
        return null
    }

    readonly property var lender: backend.presets.find(function(x) { return x.id === backend.settings.borrowTimesFrom }) || null

    function slotHelp(s) {
        if (s > 0 && page.items.length === 0 && page.lender && page.lender.id !== page.presetId
                && page.lender.counts[s] > 0)
            return qsTr("Nothing here, so %1's %2 wallpapers play then (see Settings). Add some to give this preset its own.")
                .arg(page.lender.icon + " " + page.lender.name).arg(page.slotNames[s].toLowerCase())
        if (s === 0)
            return qsTr("Plays through the day, and at sunrise, sunset and night when those lists are empty.")
        let w = slotWindow(s)
        let when = w ? qsTr("Today that is %1 to %2.").arg(w.from).arg(w.to) : ""
        if (s === 1) return qsTr("Takes over around sunrise. %1 Leave it empty to keep the day list playing.").arg(when)
        if (s === 2) return qsTr("Takes over around sunset. %1 Leave it empty to keep the day list playing.").arg(when)
        return qsTr("Takes over at night, until just before sunrise. %1 Leave it empty to keep the day list playing.").arg(when)
    }

    Label {
        anchors.centerIn: parent
        visible: !page.p.id
        text: qsTr("Choose a preset on the left")
        color: theme.colors.muted || theme.foreground
    }

    Flickable {
        anchors.fill: parent
        visible: !!page.p.id
        contentHeight: column.implicitHeight + 64
        clip: true
        boundsBehavior: Flickable.StopAtBounds
        ScrollBar.vertical: ScrollBar {}

        ColumnLayout {
            id: column
            x: 32
            y: 24
            width: parent.width - 64
            spacing: 22

            // ---- Name, icon, and playing it.
            RowLayout {
                Layout.fillWidth: true
                spacing: 14

                AbstractButton {
                    id: iconButton
                    objectName: "iconButton"
                    implicitWidth: 64
                    implicitHeight: 64
                    hoverEnabled: true
                    focusPolicy: Qt.NoFocus
                    background: Rectangle {
                        radius: theme.radius > 0 ? 12 : 0
                        color: iconButton.hovered ? Qt.rgba(theme.foreground.r, theme.foreground.g, theme.foreground.b, 0.12)
                                                  : Qt.rgba(theme.foreground.r, theme.foreground.g, theme.foreground.b, 0.06)
                    }
                    contentItem: Label {
                        text: page.p.icon || "✨"
                        textFormat: Text.PlainText
                        font.family: "Noto Color Emoji"
                        font.pixelSize: 34
                        horizontalAlignment: Text.AlignHCenter
                        verticalAlignment: Text.AlignVCenter
                    }
                    ToolTip.visible: hovered
                    ToolTip.delay: 400
                    ToolTip.text: qsTr("Change the icon")
                    onClicked: emoji.open()

                    EmojiPicker {
                        id: emoji
                        y: iconButton.height + 6
                        onChosen: function(e) { backend.setPresetIcon(page.presetId, e) }
                    }
                }

                ColumnLayout {
                    Layout.fillWidth: true
                    spacing: 2
                    TextField {
                        id: nameField
                        objectName: "nameField"
                        Layout.fillWidth: true
                        text: page.p.name || ""
                        font.pixelSize: 28
                        font.bold: true
                        Material.containerStyle: Material.Filled
                        background: Rectangle {
                            color: nameField.activeFocus || nameField.hovered
                                   ? Qt.rgba(theme.foreground.r, theme.foreground.g, theme.foreground.b, 0.06) : "transparent"
                            radius: Math.min(4, theme.radius)
                            Rectangle {
                                anchors.left: parent.left
                                anchors.right: parent.right
                                anchors.bottom: parent.bottom
                                height: 2
                                color: theme.accent
                                visible: nameField.activeFocus
                            }
                        }
                        leftPadding: 6
                        selectByMouse: true
                        onEditingFinished: backend.renamePreset(page.presetId, text)
                        Keys.onEscapePressed: { text = page.p.name; focus = false }
                        ToolTip.visible: hovered && !activeFocus
                        ToolTip.delay: 600
                        ToolTip.text: qsTr("Rename")
                    }
                    Label {
                        leftPadding: 6
                        text: page.playingNow ? qsTr("Playing now")
                            : page.p.inSeason ? qsTr("In season now")
                            : page.p.seasonal ? qsTr("Plays %1").arg(page.p.seasonLabel)
                            : page.p.isFallback ? qsTr("Plays when no season is on, and when you choose it")
                            : qsTr("Plays when you choose it")
                        color: page.playingNow ? theme.accent : (theme.colors.dark_foreground || theme.foreground)
                        font.bold: page.playingNow
                    }
                }

                Button {
                    id: playButton
                    objectName: "playPresetButton"
                    visible: !page.chosen
                    highlighted: true
                    enabled: backend.daemonRunning
                    Material.roundedScale: theme.radius
                    text: qsTr("Play this preset")
                    onClicked: backend.setMode(page.presetId)
                    ToolTip.visible: hovered
                    ToolTip.delay: 400
                    ToolTip.text: qsTr("Play only this preset, whatever the season, until you choose again")
                    contentItem: Label {
                        text: playButton.text
                        font: playButton.font
                        color: theme.accentForeground
                        horizontalAlignment: Text.AlignHCenter
                        verticalAlignment: Text.AlignVCenter
                    }
                }
                Button {
                    visible: page.chosen
                    flat: true
                    Material.roundedScale: theme.radius
                    text: qsTr("Back to the seasons")
                    onClicked: backend.setMode("auto")
                }
                IconButton {
                    glyph: "\u{F018F}"
                    tip: qsTr("Duplicate this preset")
                    onClicked: page.duplicated(backend.duplicatePreset(page.presetId))
                }
                IconButton {
                    objectName: "deletePresetButton"
                    glyph: "\u{F09E7}"
                    tip: qsTr("Delete this preset")
                    onClicked: page.deleteRequested(page.presetId, page.p.name)
                }
            }

            // ---- How it plays.
            Rectangle {
                Layout.fillWidth: true
                implicitHeight: options.implicitHeight + 32
                radius: theme.radius
                color: theme.colors.lighter_background || theme.background

                GridLayout {
                    id: options
                    x: 18
                    y: 16
                    width: parent.width - 36
                    columns: 2
                    columnSpacing: 18
                    rowSpacing: 10

                    Label { text: qsTr("Order") }
                    RowLayout {
                        spacing: 8
                        Chip {
                            objectName: "inOrderChip"
                            compact: true
                            text: qsTr("In order")
                            checked: !page.p.shuffle
                            onClicked: backend.setShuffle(page.presetId, false)
                        }
                        Chip {
                            objectName: "shuffleChip"
                            compact: true
                            glyph: "\u{F049F}"
                            text: qsTr("Shuffled")
                            checked: !!page.p.shuffle
                            tip: qsTr("Every wallpaper plays once in a random order, then a new round starts")
                            onClicked: backend.setShuffle(page.presetId, true)
                        }
                    }

                    Label { text: qsTr("New wallpapers show for") }
                    MinutesStepper {
                        minutes: page.p.defaultMinutes || 20
                        tip: qsTr("How long a wallpaper you add shows. Each one can have its own time.")
                        onChanged: function(m) { backend.setDefaultMinutes(page.presetId, m) }
                    }

                    Label { text: qsTr("Season") }
                    ColumnLayout {
                        spacing: 6
                        RowLayout {
                            spacing: 8
                            Switch {
                                id: seasonSwitch
                                objectName: "seasonSwitch"
                                checked: !!page.p.seasonal
                                onToggled: backend.setSeason(page.presetId, checked,
                                                             page.p.seasonStart || "12-01", page.p.seasonEnd || "12-31")
                            }
                            Label {
                                text: page.p.seasonal ? qsTr("Plays by itself from") : qsTr("Plays only when chosen")
                                color: theme.colors.dark_foreground || theme.foreground
                            }
                        }
                        Flow {
                            Layout.fillWidth: true
                            visible: !!page.p.seasonal
                            spacing: 8
                            SeasonDate {
                                token: page.p.seasonStart || "12-01"
                                onPicked: function(t) { backend.setSeason(page.presetId, true, t, page.p.seasonEnd) }
                            }
                            Label {
                                height: 48
                                verticalAlignment: Text.AlignVCenter
                                text: qsTr("to")
                            }
                            SeasonDate {
                                token: page.p.seasonEnd || "12-31"
                                onPicked: function(t) { backend.setSeason(page.presetId, true, page.p.seasonStart, t) }
                            }
                            Label {
                                height: 48
                                verticalAlignment: Text.AlignVCenter
                                text: "(" + (page.p.seasonLabel || "") + ")"
                                color: theme.colors.dark_foreground || theme.foreground
                            }
                        }
                    }
                }
            }

            // ---- The four lists.
            ColumnLayout {
                Layout.fillWidth: true
                spacing: 10

                Flow {
                    objectName: "slotTabs"
                    Layout.fillWidth: true
                    spacing: 8
                    Repeater {
                        model: 4
                        delegate: Chip {
                            required property int index
                            glyph: page.slotGlyphs[index]
                            text: page.slotNames[index] + "  " + Qt.locale().toString(page.p.counts ? page.p.counts[index] : 0)
                            checked: page.slot === index
                            tip: qsTr("Show the %1 list (%2)").arg(page.slotNames[index].toLowerCase()).arg(index + 1)
                            onClicked: page.slot = index
                        }
                    }
                }
                Label {
                    Layout.fillWidth: true
                    text: page.slotHelp(page.slot)
                    wrapMode: Text.Wrap
                    color: theme.colors.dark_foreground || theme.foreground
                }

                RowLayout {
                    Layout.fillWidth: true
                    visible: page.items.length > 1
                    Item { Layout.fillWidth: true }
                    Label {
                        text: qsTr("Every one in this list:")
                        color: theme.colors.dark_foreground || theme.foreground
                    }
                    Repeater {
                        model: [10, 20, 30, 60]
                        delegate: Chip {
                            required property int modelData
                            compact: true
                            text: backend.minutesLabel(modelData)
                            tip: qsTr("Show each wallpaper in this list for %1").arg(backend.minutesLabel(modelData))
                            onClicked: backend.setAllMinutes(page.presetId, page.slot, modelData)
                        }
                    }
                }

                Flow {
                    id: cards
                    objectName: "itemCards"
                    Layout.fillWidth: true
                    spacing: 18
                    readonly property int cardWidth: Math.max(200, Math.floor((width - spacing * (columnsFit - 1)) / columnsFit))
                    readonly property int columnsFit: Math.max(1, Math.floor((width + spacing) / (232 + spacing)))

                    Repeater {
                        model: page.items
                        delegate: ItemCard {
                            required property var modelData
                            required property int index
                            width: cards.cardWidth
                            itemIndex: index
                            itemCount: page.items.length
                            wallpaperId: modelData.id
                            minutes: modelData.minutes
                            presetId: page.presetId
                            slot: page.slot
                            nowPlaying: !!backend.status.current && backend.status.current.id === modelData.id
                                        && page.playingNow
                        }
                    }

                    // The way to add more, always last.
                    AbstractButton {
                        id: addCard
                        objectName: "addCard"
                        width: cards.cardWidth
                        height: Math.round(cards.cardWidth * 9 / 16) + 78
                        hoverEnabled: true
                        focusPolicy: Qt.NoFocus
                        onClicked: page.addRequested(page.presetId, page.slot,
                                                     (page.p.name || "") + " · " + page.slotNames[page.slot],
                                                     page.items.map(function(i) { return i.id }))
                        background: Rectangle {
                            radius: theme.radius
                            color: addCard.hovered ? Qt.rgba(theme.accent.r, theme.accent.g, theme.accent.b, 0.10) : "transparent"
                            border.width: 2
                            border.color: Qt.rgba(theme.foreground.r, theme.foreground.g, theme.foreground.b, addCard.hovered ? 0.45 : 0.18)
                        }
                        contentItem: ColumnLayout {
                            spacing: 6
                            Item { Layout.fillHeight: true }
                            Glyph {
                                Layout.alignment: Qt.AlignHCenter
                                text: "\u{F0415}"
                                size: 30
                                color: addCard.hovered ? theme.accent : theme.foreground
                            }
                            Label {
                                Layout.alignment: Qt.AlignHCenter
                                text: page.items.length === 0 ? qsTr("Add wallpapers to %1").arg(page.slotNames[page.slot].toLowerCase())
                                                              : qsTr("Add wallpapers")
                                font.bold: true
                            }
                            Item { Layout.fillHeight: true }
                        }
                    }
                }
            }
        }
    }
}
