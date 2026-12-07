import QtQuick
import qs.Commons
import qs.Commons as Commons
import qs.Ui
import "Model.js" as Model

// The card the waves open: what is on, the controls, which presets play.
// `host` is the bar widget, which owns the state and runs the commands.
Column {
  id: column
  property var host: null
  width: parent ? parent.width : implicitWidth
  spacing: Style.space(10)

  // ---- What is on.
  Row {
    width: parent.width
    spacing: Style.space(12)

    BorderSurface {
      id: thumbFrame
      width: Style.space(128)
      height: Style.space(72)
      radius: Style.spacing.labelGap
      color: Style.normalFillFor(host.fg, Commons.Color.accent)
      borderSpec: Border.controlSpec("normal", host.fg, Commons.Color.accent)
      clip: true

      SizedImage {
        id: thumb
        anchors.fill: parent
        anchors.margins: Style.space(1)
        crop: true
        cache: false
        url: host.popupOpen && host.showing.thumb ? "file://" + host.showing.thumb : ""
        visible: String(url) !== ""
      }
      Text {
        textFormat: Text.PlainText
        anchors.centerIn: parent
        visible: thumb.status !== Image.Ready
        text: "\u{F078D}"
        color: host.fg
        font.family: host.fontFamily
        font.pixelSize: Style.font.display
      }
      // The number the background picker shows on it.
      Rectangle {
        visible: !!host.showing.number
        x: Style.space(5)
        y: Style.space(5)
        width: Math.max(height, numberText.implicitWidth + Style.space(10))
        height: Style.space(17)
        radius: height / 2
        color: Qt.rgba(0.07, 0.06, 0.05, 0.82)
        border.color: "#e8b84a"
        border.width: 1
        Text {
          id: numberText
          anchors.centerIn: parent
          textFormat: Text.PlainText
          text: host.showing.number || ""
          color: "#f5cf6a"
          font.family: host.fontFamily
          font.pixelSize: Style.font.caption
          font.bold: true
        }
      }
    }

    Column {
      width: parent.width - thumbFrame.width - parent.spacing
      spacing: Style.space(3)
      anchors.verticalCenter: parent.verticalCenter

      Text {
        textFormat: Text.PlainText
        width: parent.width
        text: host.showing.name || host.strings.t("nothing")
        color: host.fg
        font.family: host.fontFamily
        font.pixelSize: Style.font.subtitle
        font.bold: true
        elide: Text.ElideRight
      }
      Text {
        textFormat: Text.PlainText
        width: parent.width
        visible: text !== ""
        text: host.preset ? (host.preset.icon + " " + host.preset.name
                             + " · " + host.slotNames[Math.max(0, Model.slotIndex(host.status.timeSlot))]
                             + (host.status.borrowedFrom ? " " + host.strings.t("borrowed").arg(host.status.borrowedFrom.icon + " " + host.status.borrowedFrom.name) : "")) : ""
        color: Qt.darker(host.fg, 1.3)
        font.family: host.fontFamily
        font.pixelSize: Style.font.bodySmall
        elide: Text.ElideRight
      }
      Text {
        textFormat: Text.PlainText
        width: parent.width
        text: host.stateLine()
        color: host.stateName === "playing" ? Qt.darker(host.fg, 1.5) : Commons.Color.accent
        font.family: host.fontFamily
        font.pixelSize: Style.font.bodySmall
        wrapMode: Text.Wrap
        maximumLineCount: 2
        elide: Text.ElideRight
      }
    }
  }

  // Time left of this one.
  Rectangle {
    visible: host.stateName === "playing"
    width: parent.width
    height: Style.space(4)
    radius: height / 2
    color: Qt.rgba(host.fg.r, host.fg.g, host.fg.b, 0.12)
    Rectangle {
      width: Math.round(parent.width * Model.progress(host.status, host.nowMs))
      height: parent.height
      radius: parent.radius
      color: Commons.Color.accent
    }
  }

  Text {
    textFormat: Text.PlainText
    visible: !!host.nextUp && host.running
    width: parent.width
    text: host.nextUp ? host.strings.t("next").arg(Model.clock(host.nextUp.at)).arg(host.nextUp.name) : ""
    color: Qt.darker(host.fg, 1.5)
    font.family: host.fontFamily
    font.pixelSize: Style.font.caption
    elide: Text.ElideRight
  }

  // ---- The controls. Transport keeps its order in every language.
  Row {
    anchors.horizontalCenter: parent.horizontalCenter
    spacing: Style.space(6)
    visible: host.running
    LayoutMirroring.enabled: false
    LayoutMirroring.childrenInherit: true

    Button {
      iconText: "\u{F04AE}"
      tooltipText: host.strings.t("previous")
      foreground: host.fg
      onClicked: host.tides("previous")
    }
    Button {
      iconText: host.stateName === "paused" || host.stateName === "holding" || host.stateName === "still" ? "\u{F040A}" : "\u{F03E4}"
      tooltipText: host.stateName === "paused" ? host.strings.t("resume")
                   : (host.stateName === "holding" || host.stateName === "still") ? host.strings.t("release")
                   : host.strings.t("pause")
      foreground: host.fg
      iconSize: Style.font.iconLarge
      horizontalPadding: Style.spacing.panelGap
      onClicked: host.tides("toggle")
    }
    Button {
      iconText: "\u{F04AD}"
      tooltipText: host.strings.t("nextNow")
      foreground: host.fg
      onClicked: host.tides("next")
    }
    Button {
      iconText: "\u{F0403}"
      text: host.stateName === "holding" ? host.strings.t("keepLonger") : host.strings.t("keep").arg(host.duration(host.status && host.status.holdMinutes ? host.status.holdMinutes : 60))
      tooltipText: host.strings.t("keepTip")
      foreground: host.fg
      bordered: true
      onClicked: host.tides("keep")
    }
  }

  PanelSeparator { visible: host.running; foreground: host.fg }

  // ---- Which presets play.
  Text {
    textFormat: Text.PlainText
    visible: host.running
    text: host.strings.t("playsFrom")
    color: Qt.darker(host.fg, 1.5)
    font.family: host.fontFamily
    font.pixelSize: Style.font.caption
    font.bold: true
    font.letterSpacing: 1
  }
  Flow {
    visible: host.running
    width: parent.width
    spacing: Style.space(6)

    Button {
      text: host.strings.t("season")
      iconText: "\u{F09D3}"
      tooltipText: host.strings.t("seasonTip")
      selected: host.status && host.status.mode === "auto"
      bordered: true
      foreground: host.fg
      onClicked: host.tides("mode auto")
    }
    Repeater {
      model: host.status && host.status.presets ? host.status.presets : []
      delegate: Button {
        required property var modelData
        text: (modelData.icon || "") + " " + (modelData.name || "")
        tooltipText: host.strings.t("presetTip").arg(modelData.name || "")
        selected: host.status && host.status.mode === modelData.id
        bordered: true
        foreground: host.fg
        onClicked: {
          var id = Model.safeId(modelData.id)
          if (id) host.tides("mode " + id)
        }
      }
    }
  }

  PanelSeparator { foreground: host.fg }

  Row {
    width: parent.width
    spacing: Style.space(6)
    Button {
      iconText: "\u{F078D}"
      text: host.strings.t("open")
      tooltipText: host.strings.t("openTip")
      foreground: host.fg
      onClicked: {
        host.close()
        host.tides("open")
      }
    }
    Button {
      visible: !host.running
      iconText: "\u{F040A}"
      text: host.strings.t("start")
      foreground: host.fg
      onClicked: if (host.bar) host.bar.run("systemctl --user enable --now tides.service")
    }
  }
}
