import QtQuick
import QtQuick.Controls

// A quiet small-caps heading over a group.
Label {
    textFormat: Text.PlainText
    font.pixelSize: 12
    font.letterSpacing: 1.4
    font.bold: true
    font.capitalization: Font.AllUppercase
    color: theme.colors.dark_foreground || theme.foreground
}
