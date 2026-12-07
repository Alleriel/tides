import QtQuick
import QtQuick.Controls
import QtQuick.Controls.Material
import QtQuick.Layouts

ApplicationWindow {
    id: win
    width: 1200
    height: 820
    minimumWidth: 900
    minimumHeight: 600
    visible: true
    title: "Tides"
    color: theme.background

    Material.theme: theme.light ? Material.Light : Material.Dark
    Material.accent: theme.accent
    Material.background: theme.background
    Material.foreground: theme.foreground

    readonly property bool rightToLeft: Qt.application.layoutDirection === Qt.RightToLeft
    // 0 now, 1 a preset, 2 every wallpaper, 3 settings.
    property int page: 0
    property string presetId: ""

    function openPreset(id) {
        win.presetId = id
        win.page = 1
    }

    // Single keys stay off while a field has the keyboard or a dialog is up.
    readonly property bool typing: (activeFocusItem instanceof TextInput)
                                   || addDialog.opened || newDialog.opened || deleteDialog.opened
    Shortcut { sequence: "?"; enabled: !win.typing; onActivated: help.opened ? help.close() : help.open() }
    Shortcut { sequence: "Q"; enabled: !win.typing; onActivated: Qt.quit() }
    Shortcut { sequence: "Space"; enabled: !win.typing; onActivated: backend.togglePause() }
    Shortcut { sequence: "N"; enabled: !win.typing; onActivated: backend.next() }
    Shortcut { sequence: "P"; enabled: !win.typing; onActivated: backend.previous() }
    Shortcut { sequence: "K"; enabled: !win.typing; onActivated: backend.keep(0) }
    Shortcut { sequence: "R"; enabled: !win.typing; onActivated: backend.release() }
    Shortcut { sequence: "H"; enabled: !win.typing; onActivated: win.page = 0 }
    Shortcut { sequence: "L"; enabled: !win.typing; onActivated: win.page = 2 }
    Shortcut { sequence: ","; enabled: !win.typing; onActivated: win.page = 3 }
    Shortcut { sequence: "Ctrl+N"; onActivated: newDialog.open() }
    Shortcut { sequences: [StandardKey.Undo]; enabled: !win.typing; onActivated: backend.undo() }
    Shortcut { sequences: [StandardKey.Redo, "Ctrl+Shift+Z"]; enabled: !win.typing; onActivated: backend.redo() }
    Shortcut {
        sequence: "Up"
        enabled: !win.typing
        onActivated: win.stepPreset(-1)
    }
    Shortcut {
        sequence: "Down"
        enabled: !win.typing
        onActivated: win.stepPreset(1)
    }
    Shortcut { sequence: "1"; enabled: !win.typing && win.page === 1; onActivated: presetPage.slot = 0 }
    Shortcut { sequence: "2"; enabled: !win.typing && win.page === 1; onActivated: presetPage.slot = 1 }
    Shortcut { sequence: "3"; enabled: !win.typing && win.page === 1; onActivated: presetPage.slot = 2 }
    Shortcut { sequence: "4"; enabled: !win.typing && win.page === 1; onActivated: presetPage.slot = 3 }
    Shortcut { sequence: "A"; enabled: !win.typing && win.page === 1; onActivated: presetPage.requestAdd() }

    function stepPreset(direction) {
        let list = backend.presets
        if (list.length === 0) return
        let at = -1
        for (let i = 0; i < list.length; ++i) if (list[i].id === win.presetId) at = i
        at = win.page === 1 ? Math.min(list.length - 1, Math.max(0, at + direction)) : (direction > 0 ? 0 : list.length - 1)
        win.openPreset(list[at].id)
    }

    Item {
        anchors.fill: parent
        LayoutMirroring.enabled: win.rightToLeft
        LayoutMirroring.childrenInherit: true

        RowLayout {
            anchors.fill: parent
            spacing: 0

            // ---- The sidebar: now, the presets, everything, settings.
            Rectangle {
                Layout.preferredWidth: 272
                Layout.fillHeight: true
                color: theme.colors.dark_background || theme.background

                ColumnLayout {
                    anchors.fill: parent
                    anchors.margins: 14
                    anchors.topMargin: 18
                    spacing: 4

                    RowLayout {
                        Layout.leftMargin: 8
                        Layout.bottomMargin: 14
                        spacing: 10
                        Glyph { text: "\u{F078D}"; size: 28; color: theme.accent }
                        ColumnLayout {
                            spacing: 0
                            Label { text: "Tides"; font.pixelSize: 22; font.bold: true }
                            Label {
                                text: qsTr("Wallpaper rotation")
                                font.pixelSize: 12
                                color: theme.colors.dark_foreground || theme.foreground
                            }
                        }
                    }

                    NavRow {
                        objectName: "navNow"
                        glyph: "\u{F040C}"
                        text: qsTr("Now")
                        caption: backend.status.showing ? (backend.status.showing.name || "") : ""
                        selected: win.page === 0
                        onClicked: win.page = 0
                    }

                    RowLayout {
                        Layout.fillWidth: true
                        Layout.topMargin: 16
                        Layout.leftMargin: 10
                        SectionTitle { text: qsTr("Presets"); Layout.fillWidth: true }
                        IconButton {
                            objectName: "newPresetButton"
                            diameter: 28
                            glyphSize: 16
                            glyph: "\u{F0415}"
                            tip: qsTr("New preset (Ctrl+N)")
                            onClicked: newDialog.open()
                        }
                    }

                    ListView {
                        id: presetList
                        objectName: "presetList"
                        Layout.fillWidth: true
                        Layout.fillHeight: true
                        clip: true
                        spacing: 2
                        model: backend.presets
                        boundsBehavior: Flickable.StopAtBounds
                        delegate: NavRow {
                            required property var modelData
                            required property int index
                            width: ListView.view.width
                            emoji: modelData.icon
                            text: modelData.name
                            caption: modelData.seasonal ? modelData.seasonLabel
                                     : modelData.isFallback ? qsTr("When no season matches") : qsTr("Only when chosen")
                            selected: win.page === 1 && win.presetId === modelData.id
                            live: !!backend.status.preset && backend.status.preset.id === modelData.id
                            onClicked: win.openPreset(modelData.id)
                        }
                    }

                    NavRow {
                        objectName: "navLibrary"
                        glyph: "\u{F02F9}"
                        text: qsTr("All wallpapers")
                        caption: qsTr("%Ln moving wallpapers", "", backend.library.length)
                        selected: win.page === 2
                        onClicked: win.page = 2
                    }
                    NavRow {
                        objectName: "navSettings"
                        glyph: "\u{F0493}"
                        text: qsTr("Settings")
                        selected: win.page === 3
                        onClicked: win.page = 3
                    }
                }
            }

            ColumnLayout {
                Layout.fillWidth: true
                Layout.fillHeight: true
                spacing: 0

                // Said once, at the top, while the rotation can't run.
                Rectangle {
                    objectName: "notRunningBanner"
                    Layout.fillWidth: true
                    visible: !backend.daemonRunning || (backend.problem !== "" && backend.problem.indexOf("daemon:") !== 0)
                    implicitHeight: bannerRow.implicitHeight + 20
                    readonly property color warn: theme.colors.yellow || "#e6c77c"
                    color: Qt.rgba(warn.r, warn.g, warn.b, 0.16)
                    RowLayout {
                        id: bannerRow
                        anchors.fill: parent
                        anchors.leftMargin: 24
                        anchors.rightMargin: 16
                        spacing: 12
                        Glyph { text: "\u{F0026}"; size: 18; color: theme.colors.yellow || theme.foreground }
                        Label {
                            Layout.fillWidth: true
                            wrapMode: Text.Wrap
                            text: !backend.daemonRunning
                                  ? qsTr("The rotation isn't running, so the wallpaper won't change. Your presets are saved either way.")
                                  : backend.problem
                        }
                        Button {
                            visible: !backend.daemonRunning
                            text: qsTr("Start it")
                            flat: true
                            Material.roundedScale: theme.radius
                            onClicked: backend.startDaemon()
                        }
                    }
                }

                StackLayout {
                    Layout.fillWidth: true
                    Layout.fillHeight: true
                    currentIndex: win.page

                    NowPage {
                        objectName: "nowPage"
                        onOpenPreset: function(id) { win.openPreset(id) }
                    }
                    PresetPage {
                        id: presetPage
                        objectName: "presetPage"
                        presetId: win.presetId
                        function requestAdd() {
                            addRequested(presetId, slot, (p.name || "") + " · " + slotNames[slot],
                                         items.map(function(i) { return i.id }))
                        }
                        onAddRequested: function(presetId, slot, listName, already) {
                            addDialog.openFor(presetId, slot, listName, already)
                        }
                        onDeleteRequested: function(presetId, name) {
                            deleteDialog.presetId = presetId
                            deleteDialog.presetName = name
                            deleteDialog.open()
                        }
                        onDuplicated: function(newId) { if (newId) win.openPreset(newId) }
                    }
                    LibraryPage {
                        objectName: "libraryPage"
                        onOpenPreset: function(id) { win.openPreset(id) }
                    }
                    SettingsPage {
                        objectName: "settingsPage"
                    }
                }
            }
        }
    }

    AddDialog { id: addDialog; objectName: "addDialog" }

    Dialog {
        id: newDialog
        objectName: "newDialog"
        anchors.centerIn: Overlay.overlay
        modal: true
        title: qsTr("New preset")
        property string icon: "✨"
        Material.roundedScale: theme.radius
        background: Rectangle {
            color: theme.background
            border.color: theme.colors.selection || theme.accent
            radius: theme.radius
        }
        standardButtons: Dialog.Ok | Dialog.Cancel
        onOpened: {
            newName.text = ""
            newDialog.icon = "✨"
            newName.forceActiveFocus()
        }
        onAccepted: win.openPreset(backend.createPreset(newName.text, newDialog.icon))

        RowLayout {
            spacing: 12
            LayoutMirroring.enabled: win.rightToLeft
            LayoutMirroring.childrenInherit: true
            AbstractButton {
                id: newIcon
                implicitWidth: 52
                implicitHeight: 52
                focusPolicy: Qt.NoFocus
                hoverEnabled: true
                background: Rectangle {
                    radius: Math.min(8, theme.radius)
                    color: Qt.rgba(theme.foreground.r, theme.foreground.g, theme.foreground.b, newIcon.hovered ? 0.14 : 0.06)
                }
                contentItem: Label {
                    text: newDialog.icon
                    font.family: "Noto Color Emoji"
                    font.pixelSize: 26
                    horizontalAlignment: Text.AlignHCenter
                    verticalAlignment: Text.AlignVCenter
                }
                onClicked: newEmoji.open()
                ToolTip.visible: hovered
                ToolTip.text: qsTr("Choose an icon")
                EmojiPicker {
                    id: newEmoji
                    y: newIcon.height + 6
                    onChosen: function(e) { newDialog.icon = e }
                }
            }
            TextField {
                id: newName
                objectName: "newName"
                implicitWidth: 300
                placeholderText: qsTr("Name, like Winter evenings")
                Material.roundedScale: theme.radius
                onAccepted: newDialog.accept()
            }
        }
    }

    Dialog {
        id: deleteDialog
        objectName: "deleteDialog"
        property string presetId: ""
        property string presetName: ""
        anchors.centerIn: Overlay.overlay
        modal: true
        title: qsTr("Delete %1?").arg(presetName)
        Material.roundedScale: theme.radius
        background: Rectangle {
            color: theme.background
            border.color: theme.colors.selection || theme.accent
            radius: theme.radius
        }
        standardButtons: Dialog.Cancel | Dialog.Ok
        onAccepted: {
            backend.deletePreset(presetId)
            win.page = 0
        }
        Item {
            implicitWidth: 380
            implicitHeight: deleteText.implicitHeight
            Label {
                id: deleteText
                width: parent.width
                wrapMode: Text.Wrap
                text: qsTr("The wallpapers stay where they are; only this preset goes. Ctrl+Z brings it back.")
            }
        }
    }

    Popup {
        id: help
        objectName: "help"
        anchors.centerIn: Overlay.overlay
        modal: true
        focus: true
        padding: 24
        background: Rectangle {
            color: theme.background
            border.color: theme.colors.selection || theme.accent
            radius: theme.radius
        }

        ColumnLayout {
            spacing: 8
            LayoutMirroring.enabled: win.rightToLeft
            LayoutMirroring.childrenInherit: true

            Label {
                text: qsTr("Keyboard")
                font.bold: true
                font.pixelSize: 18
                Layout.bottomMargin: 6
            }
            Repeater {
                model: [
                    { keys: "Space", action: qsTr("Pause, or carry on") },
                    { keys: "N", action: qsTr("Next wallpaper") },
                    { keys: "P", action: qsTr("Previous wallpaper") },
                    { keys: "K", action: qsTr("Keep this one a while") },
                    { keys: "R", action: qsTr("Back to the rotation") },
                    { keys: "↑ ↓", action: qsTr("Go through the presets") },
                    { keys: "1 2 3 4", action: qsTr("All day, sunrise, sunset and night lists") },
                    { keys: "A", action: qsTr("Add wallpapers to the list") },
                    { keys: "H", action: qsTr("Now") },
                    { keys: "L", action: qsTr("All wallpapers") },
                    { keys: ",", action: qsTr("Settings") },
                    { keys: "Ctrl+N", action: qsTr("New preset") },
                    { keys: "Ctrl+Z", action: qsTr("Undo") },
                    { keys: "Ctrl+Shift+Z", action: qsTr("Redo") },
                    { keys: "?", action: qsTr("Show or hide the shortcuts") },
                    { keys: "Q", action: qsTr("Quit") }
                ]
                delegate: RowLayout {
                    required property var modelData
                    spacing: 24

                    Label {
                        Layout.preferredWidth: 110
                        text: modelData.keys
                        color: theme.accent
                        font.bold: true
                    }
                    Label { text: modelData.action }
                }
            }
        }
    }
}
