// [rc4l] What ZScript costs a game with no ZSCRIPT lump: a room of imps fighting a god-mode player, its tic times gated against a baseline that a build without ZScript saves.
//
// usage:  node scenarios/zscriptcost.mjs --engine PATH --update   # save the baseline from a build without ZScript
//         node scenarios/zscriptcost.mjs [--engine PATH]          # gate a build with ZScript against it
import { UdmfMap, wad, mapLumps } from "../src/udmf.mjs";
import { runScenarioIfMain, compareEachLaunch, MUTE } from "../src/template.mjs";
import * as cap from "../src/capture.mjs";
import * as telemetry from "../src/telemetry.mjs";

// [rc4l] Enough imps that the playsim's tic time is well above the clock's grain, in a room every one of them sees the player from.
export const COST_GRID = { columns: 24, rows: 16, spacing: 96 };
export const COST_COUNTERS = ["tic/playsim", "sim/thinkers"];
// [rc4l] Monsters on, which fuactl's config turns off, and frames held to the tic rate, so the counters' per-frame median is one tic's.
export const COST_SIDE = { name: "vk", launchCvars: { ...MUTE, sv_nomonsters: 0, vid_maxfps: 35 } };
// [rc4l] The imps crowd the player for the first tics, so both builds are read at the same tics, once the crowd has settled.
const SETTLE_TICS = 700;
const READ_GAP_TICS = 70;
const READS = 5;

export function buildCostWad({ columns, rows, spacing } = COST_GRID) {
  const m = new UdmfMap();
  const width = (columns + 1) * spacing, depth = (rows + 4) * spacing;
  m.room(0, 0, width, depth, { heightfloor: 0, heightceiling: 256, texturefloor: "FLOOR4_8", textureceiling: "CEIL3_5", lightlevel: 192 },
    () => ({ side: { texturemiddle: "STARTAN2" } }));
  m.thing({ x: width / 2, y: spacing, angle: 90, type: 1 });
  for (let r = 0; r < rows; r++)
    for (let col = 0; col < columns; col++)
      m.thing({ x: (col + 1) * spacing, y: (r + 4) * spacing, angle: 270, type: 3001 });
  return wad(mapLumps("MAP01", m));
}

// [rc4l] The counters this gate reads, from each read's rows, as one median reading per counter.
export function costReadings(runs, names = COST_COUNTERS) {
  return telemetry.medianReadings(runs.map((rows) => names.map((n) => rows.find((r) => r.name === n) ?? { name: n, available: false })));
}

// [rc4l] The verdict: a counter the engine never measured fails, then the gate's own.
export function judgeCost(label, readings, gate) {
  const missing = readings.filter((r) => !r.available).map((r) => r.name);
  if (missing.length) return { line: `FAIL ${label}: no reading for ${missing.join(", ")}`, failed: 1 };
  const read = readings.map((r) => `${r.name} p50 ${Number(r.p50).toFixed(3)}`).join(", ");
  if (gate.saved) return { line: `PASS ${label}: baseline saved to ${gate.saved} (${read})`, failed: 0 };
  return gate.pass ? { line: `PASS ${label}: ${read}`, failed: 0 } : { line: `FAIL ${label}: slower than the baseline (${read})`, failed: 1 };
}

export async function judgeLaunch(c, inst, label) {
  await cap.exec(c, "god");
  await cap.waitTics(c, SETTLE_TICS, { timeoutMs: 60000 });
  const runs = [];
  for (let i = 0; i < READS; i++) {
    if (i > 0) await cap.waitTics(c, READ_GAP_TICS);
    runs.push([...telemetry.parseConsoleJson(await cap.exec(c, "fua_stats json tic/", cap.SLOW_COMMAND)),
      ...telemetry.parseConsoleJson(await cap.exec(c, "fua_stats json sim/", cap.SLOW_COMMAND))]);
  }
  const readings = costReadings(runs);
  const gate = readings.every((r) => r.available) ? telemetry.perfGate("zscriptcost", readings, { update: process.argv.includes("--update") }) : { pass: false };
  if (!gate.saved && gate.rows) for (const l of telemetry.formatCompare(gate.rows)) console.log(l);
  return judgeCost(label, readings, gate);
}

runScenarioIfMain(import.meta.url, () => ({ name: "zscriptcost", wad: buildCostWad(), maps: ["MAP01"], sides: [COST_SIDE], judgeLaunch }), compareEachLaunch);
