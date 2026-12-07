import QtQuick
import QtQuick.Controls
import QtQuick.Controls.Material
import QtQuick.Layouts

// Every moving wallpaper, with the presets each is in: show one now, or
// put it in a preset.
Item {
    id: page
    signal openPreset(string id)
    property string themeFilter: ""

    readonly property var themes: {
        let seen = []
        let lib = backend.library
        for (let i = 0; i < lib.length; ++i)
            if (seen.indexOf(lib[i].theme) < 0) seen.push(lib[i].theme)
        return seen
    }
    readonly property var shown: backend.library.filter(function(w) { return page.themeFilter === "" || w.theme === page.themeFilter })

    ColumnLayout {
        anchors.fill: parent
        anchors.leftMargin: 32
        anchors.rightMargin: 20
        anchors.topMargin: 24
        spacing: 14

        RowLayout {
            Layout.fillWidth: true
            Layout.rightMargin: 12
            Label {
                text: qsTr("All moving wallpapers")
                font.pixelSize: 28
                font.bold: true
            }
            Item { Layout.fillWidth: true }
            Label {
                text: qsTr("%Ln wallpapers", "", page.shown.length)
                color: theme.colors.dark_foreground || theme.foreground
            }
        }

        Flow {
            Layout.fillWidth: true
            spacing: 8
            visible: page.themes.length > 1
            Chip {
                compact: true
                text: qsTr("Every theme")
                checked: page.themeFilter === ""
                onClicked: page.themeFilter = ""
            }
            Repeater {
                model: page.themes
                delegate: Chip {
                    required property string modelData
                    compact: true
                    text: modelData
                    checked: page.themeFilter === modelData
                    onClicked: page.themeFilter = modelData
                }
            }
        }

        GridView {
            id: grid
            objectName: "libraryGrid"
            Layout.fillWidth: true
            Layout.fillHeight: true
            clip: true
            cellWidth: Math.floor(width / Math.max(1, Math.floor(width / 250)))
            cellHeight: Math.round((cellWidth - 18) * 9 / 16) + 84
            model: page.shown
            boundsBehavior: Flickable.StopAtBounds
            ScrollBar.vertical: ScrollBar {}

            delegate: Item {
                id: cell
                required property var modelData
                readonly property var inPresets: backend.presets.filter(function(p) { return p.lists.some(function(l) { return l.some(function(i) { return i.id === cell.modelData.id }) }) })
                readonly property bool onNow: !!backend.status.showing && backend.status.showing.id === modelData.id
                width: grid.cellWidth
                height: grid.cellHeight
                HoverHandler { id: hover }

                ColumnLayout {
                    anchors.fill: parent
                    anchors.rightMargin: 18
                    anchors.bottomMargin: 10
                    spacing: 6

                    Item {
                        Layout.fillWidth: true
                        Layout.preferredHeight: Math.round(width * 9 / 16)
                        WallpaperThumb {
                            anchors.fill: parent
                            wallpaper: cell.modelData
                        }
                        Rectangle {
                            visible: cell.onNow
                            anchors.fill: parent
                            color: "transparent"
                            border.width: 3
                            border.color: theme.accent
                            radius: theme.radius
                        }
                        Row {
                            anchors.top: parent.top
                            anchors.right: parent.right
                            anchors.margins: 6
                            spacing: 6
                            opacity: hover.hovered ? 1 : 0
                            visible: opacity > 0
                            Behavior on opacity { NumberAnimation { duration: 140; easing.type: Easing.OutCubic } }
                            IconButton {
                                diameter: 32
                                glyphSize: 17
                                filled: true
                                glyph: "\u{F040A}"
                                tip: qsTr("Show it now for %1").arg(backend.minutesLabel(backend.settings.holdMinutes))
                                enabled: backend.daemonRunning
                                onClicked: backend.play(cell.modelData.id, 0)
                            }
                            IconButton {
                                id: addTo
                                diameter: 32
                                glyphSize: 17
                                filled: true
                                glyph: "\u{F0415}"
                                tip: qsTr("Add to a preset")
                                onClicked: addMenu.popup(addTo, 0, addTo.height + 4)
                                Menu {
                                    id: addMenu
                                    Material.roundedScale: theme.radius
                                    Repeater {
                                        model: backend.presets
                                        delegate: MenuItem {
                                            required property var modelData
                                            text: modelData.icon + "  " + modelData.name
                                            onTriggered: backend.addItems(modelData.id, 0, [cell.modelData.id])
                                        }
                                    }
                                }
                            }
                        }
                    }

                    Label {
                        Layout.fillWidth: true
                        text: cell.modelData.name
                        textFormat: Text.PlainText
                        elide: Text.ElideRight
                        font.bold: true
                    }
                    Flow {
                        Layout.fillWidth: true
                        Layout.preferredHeight: 26
                        clip: true
                        spacing: 4
                        Label {
                            visible: cell.inPresets.length === 0
                            text: qsTr("In no preset yet")
                            font.pixelSize: 12
                            color: theme.colors.muted || theme.foreground
                        }
                        Repeater {
                            model: cell.inPresets
                            delegate: Chip {
                                required property var modelData
                                compact: true
                                text: modelData.icon + " " + modelData.name
                                tip: qsTr("Open %1").arg(modelData.name)
                                onClicked: page.openPreset(modelData.id)
                            }
                        }
                    }
                }
            }
        }
    }
}
