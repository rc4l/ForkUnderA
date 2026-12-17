import { test } from "node:test";
import assert from "node:assert/strict";
import { buildPolyobjSeamWad, STEP, MEET_TIC, STEPS, BOXES } from "../scenarios/polyobjseam.mjs";
import { readWad, parseUdmf } from "../src/udmf.mjs";
import { SPECIAL, ENGINE_THING } from "../src/doomnums.mjs";

const maps = (buf) => readWad(buf).filter((l) => l.name === "TEXTMAP").map((l) => parseUdmf(l.data.toString("latin1")));
const spawns = (u) => u.thing.filter((t) => t.type === ENGINE_THING.PolySpawn).map((t) => t.x).sort((a, b) => a - b);

test("the door's first half starts its mirror, and only MAP01 runs the script", () => {
  const lumps = readWad(buildPolyobjSeamWad()).map((l) => l.name);
  assert.equal(lumps.filter((n) => n === "BEHAVIOR").length, 1);
  const [u] = maps(buildPolyobjSeamWad());
  const starts = u.linedef.filter((l) => l.special === SPECIAL.Polyobj_StartLine);
  assert.deepEqual(starts.map((l) => [l.arg0, l.arg1]), [[1, 2], [2, 0]]);
});

test("the still maps hold the halves where half of the meeting tic and of the tic before leave them", () => {
  const [closed, meet, before] = maps(buildPolyobjSeamWad());
  assert.deepEqual(spawns(closed), [-48, 48]);
  assert.deepEqual(spawns(meet), [-48 - STEP / 2, 48 + STEP / 2]);
  assert.deepEqual(spawns(before), [-48 - (3 * STEP) / 2, 48 + (3 * STEP) / 2]);
});

test("the steps reach the meeting tic, each entered at fraction 0 and pictured at half", () => {
  const steps = (s) => s.commands.filter((c) => c === "fua_debug_steptic").length;
  assert.equal(steps(STEPS[0]) + steps(STEPS[1]), MEET_TIC);
  for (const s of STEPS.slice(0, 2)) assert.deepEqual(s.commands.filter((c) => /ticfrac/.test(c)).slice(-2), ["fua_debug_ticfrac 0", "fua_debug_ticfrac 500"]);
  assert.deepEqual(Object.values(BOXES.MAP01).map((b) => b.pair), [["before", "still48"], ["meet", "still16"]]);
});
