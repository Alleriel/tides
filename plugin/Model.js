.pragma library

// Reading Tides' status.json for the bar. Everything here takes plain
// values, so it is checked with node (tests/model.test.js) as well.

// The parsed status, or null when the text isn't a whole status (missing,
// or caught while the daemon was writing it).
function parseStatus(text) {
    if (!text || text.length > 512 * 1024) return null
    try {
        var o = JSON.parse(text)
        return o && typeof o === "object" && o.version === 1 ? o : null
    } catch (e) {
        return null
    }
}

// Whether the process that wrote it is the one still running is checked by
// the widget; this only says how old the status is.
function isoMs(iso) {
    var t = Date.parse(iso || "")
    return isNaN(t) ? NaN : t
}

function minutesLeft(status, nowMs) {
    if (!status) return -1
    var until = status.state === "holding" ? (status.hold && status.hold.until) : (status.current && status.current.endsAt)
    var t = isoMs(until)
    return isNaN(t) ? -1 : Math.max(0, Math.ceil((t - nowMs) / 60000))
}

function progress(status, nowMs) {
    if (!status || status.state !== "playing" || !status.current) return 0
    var a = isoMs(status.current.startedAt), b = isoMs(status.current.endsAt)
    if (isNaN(a) || isNaN(b) || b <= a) return 0
    return Math.min(1, Math.max(0, (nowMs - a) / (b - a)))
}

// Ids go into a command line, so only the shapes Tides makes pass.
function safeId(id) {
    return typeof id === "string" && /^[a-z0-9][a-z0-9-]{0,63}$/.test(id) ? id : ""
}

function clock(iso) {
    var t = isoMs(iso)
    if (isNaN(t)) return ""
    var d = new Date(t)
    var h = d.getHours(), m = d.getMinutes()
    return (h < 10 ? "0" : "") + h + ":" + (m < 10 ? "0" : "") + m
}

function durationLabel(minutes) {
    if (minutes < 60) return { key: "minutes", value: minutes }
    if (minutes % 60 === 0) return { key: "hours", value: minutes / 60 }
    return { key: "hoursMinutes", value: Math.floor(minutes / 60), extra: minutes % 60 }
}

// The bar icon for each state: waves while it rotates.
function glyphFor(status, running) {
    if (!running || !status) return "\u{F078D}"
    switch (status.state) {
    case "paused": return "\u{F03E5}"
    case "holding": return "\u{F0403}"
    case "still": return "\u{F0403}"
    case "gaming": return "\u{F0297}"
    default: return "\u{F078D}"
    }
}

function slotIndex(key) {
    return ["allday", "sunrise", "sunset", "night"].indexOf(key || "allday")
}

if (typeof module !== "undefined") module.exports = { parseStatus, minutesLeft, progress, safeId, clock, durationLabel, glyphFor, slotIndex }
