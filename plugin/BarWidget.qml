import QtQuick
import Quickshell
import Quickshell.Io
import qs.Commons
import qs.Commons as Commons
import qs.Ui
import "Model.js" as Model

// The bar's handle on Tides: the waves show it is rotating (a pin while a
// wallpaper is kept, a pause sign while paused). Left click opens the card,
// double click opens the Tides window, right click skips to the next
// wallpaper, middle click pauses.
BarWidget {
  id: root
  moduleName: "alleriel.tides"
  implicitWidth: button.implicitWidth
  implicitHeight: button.implicitHeight

  Commons.Translations { id: translations; directory: Qt.resolvedUrl("i18n") }
  readonly property alias strings: translations

  // Guarded: the widget is built once before the bar is handed to it.
  readonly property color fg: bar ? bar.foreground : Commons.Color.foreground
  readonly property string fontFamily: bar ? bar.fontFamily : Style.font.family

  // What the bar checks before and while it shows the tooltip.
  readonly property bool tooltipHovered: leftClicks.containsMouse

  property var status: null
  property bool running: false
  property bool popupOpen: false
  property real nowMs: Date.now()

  readonly property string stateName: status ? (status.state || "") : ""
  readonly property var showing: status && status.showing ? status.showing : ({})
  readonly property var preset: status && status.preset ? status.preset : null
  readonly property int minutesLeft: Model.minutesLeft(status, nowMs)
  readonly property var nextUp: status && status.next && status.next.length > 0 ? status.next[0] : null
  readonly property var slotNames: [strings.t("slot.day"), strings.t("slot.sunrise"), strings.t("slot.sunset"), strings.t("slot.night")]

  function close() { popupOpen = false }

  function duration(minutes) {
    var d = Model.durationLabel(minutes)
    if (d.key === "hoursMinutes") return strings.t("duration.hoursMinutes").arg(d.value).arg(d.extra)
    return strings.tn("duration." + d.key, d.value).arg(Commons.I18n.formatNumber(d.value))
  }

  // One click opens the card. A second soon after opens the window, whether
  // it arrives as a double click or (when the card opening took the pointer
  // away for a moment) as a click of its own.
  function leftClick() {
    if (doubleClick.running) {
      openWindow()
      return
    }
    doubleClick.restart()
    popupOpen = !popupOpen
  }

  function openWindow() {
    doubleClick.stop()
    popupOpen = false
    tides("open")
  }

  function tides(args) {
    if (root.bar) root.bar.run("tides " + args)
  }

  function stateLine() {
    if (!root.running) return strings.t("state.notRunning")
    switch (root.stateName) {
    case "paused": return strings.t("state.paused")
    case "holding": return strings.t("state.holding").arg(Model.clock(root.status.hold.until))
    case "still": return strings.t("state.still")
    case "gaming": return strings.t("state.gaming")
    case "empty": return strings.t("state.empty")
    default:
      return root.minutesLeft >= 0 ? strings.t("state.playing").arg(root.duration(root.minutesLeft)) : ""
    }
  }

  function tooltip() {
    if (!root.running) return strings.t("tooltip.notRunning") + "\n" + strings.t("tooltip.hint")
    var name = root.showing.name || ""
    return strings.t("tooltip.showing").arg(name) + (root.stateName === "playing" ? "" : "\n" + stateLine())
      + "\n" + strings.t("tooltip.hint")
  }

  // The daemon rewrites status.json on every change; the file is the
  // whole interface, so the bar needs nothing running of its own.
  FileView {
    id: statusFile
    path: Quickshell.env("HOME") + "/.local/state/tides/status.json"
    watchChanges: true
    printErrors: false
    onFileChanged: reload()
    onLoaded: {
      var s = Model.parseStatus(text())
      if (s) {
        root.status = s
        aliveCheck.running = true
      }
    }
    onLoadFailed: {
      root.status = null
      root.running = false
    }
  }

  // A status left behind by a daemon that has stopped is not "running":
  // check that its process is still there.
  Process {
    id: aliveCheck
    command: ["sh", "-c", "[ \"$(cat /proc/" + (root.status && root.status.pid ? Number(root.status.pid) : 0) + "/comm 2>/dev/null)\" = tides ]"]
    onExited: function(code) { root.running = code === 0 }
  }

  // Time left moves on while the card is open; nothing ticks otherwise.
  Timer {
    interval: 15000
    repeat: true
    running: root.popupOpen
    triggeredOnStart: true
    onTriggered: root.nowMs = Date.now()
  }

  // A second left click this soon after the first makes a double click.
  Timer { id: doubleClick; interval: Qt.styleHints.mouseDoubleClickInterval }

  BarIconButton {
    id: button
    anchors.fill: parent
    bar: root.bar
    slotSize: Style.bar.statusSlot
    text: Model.glyphFor(root.status, root.running)
    opacity: root.running ? 1 : 0.55
    tooltipText: root.tooltip()

    heldButtons: leftClicks.pressed ? Qt.LeftButton : Qt.NoButton

    // Right and middle clicks come through the button; left clicks have
    // the area below.
    onPressed: function(mouseButton) {
      if (mouseButton === Qt.RightButton) root.tides("next")
      else if (mouseButton === Qt.MiddleButton) root.tides("toggle")
      else root.leftClick()
    }
  }

  // Omarchy's button only knows single clicks: a double click it doesn't
  // take falls through to the bar, which steps its background. This area
  // over it takes left clicks and double clicks itself. Lying on top, it
  // gets the hover the button would, so the widget asks for the tooltip
  // itself: the bar shows one only while its target says it is hovered,
  // and the button below never is.
  MouseArea {
    id: leftClicks
    anchors.fill: button
    acceptedButtons: Qt.LeftButton
    hoverEnabled: true
    cursorShape: Qt.PointingHandCursor
    onEntered: if (root.bar) root.bar.showTooltip(root, button.tooltipText)
    onExited: if (root.bar) root.bar.hideTooltip(root)
    onPressed: if (root.bar) root.bar.hideTooltip(root)
    onClicked: root.leftClick()
    onDoubleClicked: root.openWindow()
  }

  PopupCard {
    id: popup
    anchorItem: root
    bar: root.bar
    owner: root
    open: root.popupOpen
    contentWidth: popup.fittedContentWidth(Style.space(360))
    contentHeight: popup.fittedContentHeight(column.implicitHeight)

    Card {
      id: column
      host: root
      width: parent.width
    }
  }
}
