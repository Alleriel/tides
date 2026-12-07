import QtQuick
import QtQuick.Controls
import QtQuick.Controls.Material
import QtQuick.Layouts

// Picks wallpapers to add to one of a preset's lists. Those already in it
// are marked and can't be picked twice.
Dialog {
    id: dialog
    property string presetId: ""
    property int slot: 0
    property string listName: ""
    property var already: []
    property var chosen: []

    modal: true
    anchors.centerIn: Overlay.overlay
    width: Math.min(Overlay.overlay ? Overlay.overlay.width - 80 : 900, 980)
    height: Math.min(Overlay.overlay ? Overlay.overlay.height - 80 : 700, 760)
    padding: 20
    title: qsTr("Add to %1").arg(listName)
    Material.roundedScale: theme.radius
    background: Rectangle {
        color: theme.background
        border.color: theme.colors.selection || theme.accent
        radius: theme.radius
    }

    function openFor(presetId, slot, listName, already) {
        dialog.presetId = presetId
        dialog.slot = slot
        dialog.listName = listName
        dialog.already = already
        dialog.chosen = []
        dialog.open()
    }

    function toggle(id) {
        var next = dialog.chosen.slice()
        var at = next.indexOf(id)
        if (at >= 0) next.splice(at, 1)
        else next.push(id)
        dialog.chosen = next
    }

    onAccepted: if (chosen.length > 0) backend.addItems(presetId, slot, chosen)

    contentItem: ColumnLayout {
        spacing: 12
        LayoutMirroring.enabled: Qt.application.layoutDirection === Qt.RightToLeft
        LayoutMirroring.childrenInherit: true

        Label {
            Layout.fillWidth: true
            text: qsTr("Only moving wallpapers are listed. Rest the pointer on one to see it move.")
            wrapMode: Text.Wrap
            color: theme.colors.dark_foreground || theme.foreground
        }

        GridView {
            id: grid
            objectName: "addGrid"
            Layout.fillWidth: true
            Layout.fillHeight: true
            clip: true
            cellWidth: Math.floor(width / Math.max(1, Math.floor(width / 220)))
            cellHeight: Math.round((cellWidth - 14) * 9 / 16) + 50
            model: backend.library
            ScrollBar.vertical: ScrollBar {}
            delegate: Item {
                id: cell
                required property var modelData
                readonly property bool added: dialog.already.indexOf(modelData.id) >= 0
                readonly property bool picked: dialog.chosen.indexOf(modelData.id) >= 0
                width: grid.cellWidth
                height: grid.cellHeight

                Rectangle {
                    anchors.fill: parent
                    anchors.margins: 4
                    radius: theme.radius
                    color: cell.picked ? Qt.rgba(theme.accent.r, theme.accent.g, theme.accent.b, 0.18) : "transparent"
                    border.width: cell.picked ? 2 : 0
                    border.color: theme.accent
                }

                ColumnLayout {
                    anchors.fill: parent
                    anchors.margins: 7
                    spacing: 6
                    opacity: cell.added ? 0.45 : 1

                    WallpaperThumb {
                        Layout.fillWidth: true
                        Layout.preferredHeight: Math.round(width * 9 / 16)
                        wallpaper: cell.modelData
                    }
                    Label {
                        Layout.fillWidth: true
                        text: cell.modelData.name
                        textFormat: Text.PlainText
                        elide: Text.ElideRight
                        font.bold: cell.picked
                    }
                }

                Rectangle {
                    visible: cell.picked || cell.added
                    anchors.right: parent.right
                    anchors.top: parent.top
                    anchors.margins: 12
                    width: 26
                    height: 26
                    radius: 13
                    color: cell.added ? (theme.colors.muted || "#777") : theme.accent
                    Glyph {
                        anchors.centerIn: parent
                        text: "\u{F012C}"
                        size: 16
                        color: theme.accentForeground
                    }
                }

                MouseArea {
                    anchors.fill: parent
                    enabled: !cell.added
                    cursorShape: Qt.PointingHandCursor
                    acceptedButtons: Qt.LeftButton
                    onClicked: dialog.toggle(cell.modelData.id)
                    onDoubleClicked: {
                        if (!cell.picked) dialog.toggle(cell.modelData.id)
                        dialog.accept()
                    }
                }
                ToolTip.visible: cell.added && hoverHint.hovered
                ToolTip.text: qsTr("Already in this list")
                HoverHandler { id: hoverHint }
            }
        }
    }

    footer: DialogButtonBox {
        alignment: Qt.AlignRight
        background: Item {}
        Button {
            text: qsTr("Cancel")
            flat: true
            DialogButtonBox.buttonRole: DialogButtonBox.RejectRole
            Material.roundedScale: theme.radius
        }
        Button {
            id: addButton
            objectName: "addButton"
            text: dialog.chosen.length > 0 ? qsTr("Add %Ln", "", dialog.chosen.length) : qsTr("Add")
            enabled: dialog.chosen.length > 0
            highlighted: true
            DialogButtonBox.buttonRole: DialogButtonBox.AcceptRole
            Material.roundedScale: theme.radius
            contentItem: Label {
                text: addButton.text
                font: addButton.font
                color: theme.accentForeground
                horizontalAlignment: Text.AlignHCenter
                verticalAlignment: Text.AlignVCenter
            }
        }
    }
}
