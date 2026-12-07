import QtQuick
import QtQuick.Controls

// An icon from the Nerd Font the desktop ships, sized and coloured like text.
Label {
    property int size: 18
    font.family: "JetBrainsMono Nerd Font"
    font.pixelSize: size
    horizontalAlignment: Text.AlignHCenter
    verticalAlignment: Text.AlignVCenter
    textFormat: Text.PlainText
}
