// The bar plugin's status reading (plugin/Model.js), run with node.
const fs = require("fs")
const path = require("path")
const assert = require("assert")

const source = fs.readFileSync(path.join(__dirname, "../plugin/Model.js"), "utf8").replace(/^\.pragma library\s*$/m, "")
const module_ = { exports: {} }
new Function("module", source)(module_)
const M = module_.exports

// Only a whole status passes; a half-written file or junk gives null.
assert.strictEqual(M.parseStatus(""), null)
assert.strictEqual(M.parseStatus("{\"version\": 1, \"state\": \"play"), null)
assert.strictEqual(M.parseStatus("[1,2]"), null)
assert.strictEqual(M.parseStatus("{\"version\": 2}"), null)
const s = M.parseStatus(JSON.stringify({
    version: 1, state: "playing",
    current: { startedAt: "2026-12-07T02:00:00", endsAt: "2026-12-07T02:20:00" },
    hold: {}
}))
assert.ok(s)

const at = (iso) => Date.parse(iso)
assert.strictEqual(M.minutesLeft(s, at("2026-12-07T02:05:00")), 15)
assert.strictEqual(M.minutesLeft(s, at("2026-12-07T02:30:00")), 0)
assert.ok(Math.abs(M.progress(s, at("2026-12-07T02:10:00")) - 0.5) < 1e-9)
const held = { version: 1, state: "holding", hold: { until: "2026-12-07T03:00:00" } }
assert.strictEqual(M.minutesLeft(held, at("2026-12-07T02:00:30")), 60)
assert.strictEqual(M.progress(held, at("2026-12-07T02:00:30")), 0)

// Only ids shaped like Tides' own reach a command line.
assert.strictEqual(M.safeId("christmas"), "christmas")
assert.strictEqual(M.safeId("rainy-days-2"), "rainy-days-2")
assert.strictEqual(M.safeId("x; rm -rf ~"), "")
assert.strictEqual(M.safeId("<img src=x>"), "")
assert.strictEqual(M.safeId(""), "")
assert.strictEqual(M.safeId(null), "")

assert.deepStrictEqual(M.durationLabel(20), { key: "minutes", value: 20 })
assert.deepStrictEqual(M.durationLabel(120), { key: "hours", value: 2 })
assert.deepStrictEqual(M.durationLabel(90), { key: "hoursMinutes", value: 1, extra: 30 })
assert.strictEqual(M.glyphFor(null, false), "\u{F078D}")
assert.strictEqual(M.glyphFor({ state: "paused" }, true), "\u{F03E5}")
assert.strictEqual(M.slotIndex("sunset"), 2)
assert.strictEqual(M.clock("2026-12-07T08:05:00"), "08:05")
console.log("plugin model: all good")
