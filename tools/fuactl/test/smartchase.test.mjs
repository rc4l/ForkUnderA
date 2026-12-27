import { test } from "node:test";
import assert from "node:assert/strict";
import { buildLanesMap, buildLanesWad, cvarOf, tagOf, COUNTERS, LANES, SIDES, WALKERS, COUNT_AFTER_TICS } from "../scenarios/smartchase.mjs";
import { judgeCounter } from "../src/template.mjs";
import { parseUdmf } from "../src/udmf.mjs";

test("each lane is a sector of its own with walkers of its kinds, none sharing a tid or a spot", () => {
  const u = parseUdmf(buildLanesMap().textmap()), walkers = u.thing.filter((t) => t.id);
  assert.equal(walkers.length, LANES.reduce((n, l) => n + 4 * l.kinds.length, 0));
  assert.equal(new Set(walkers.map((t) => t.id)).size, walkers.length);
  assert.equal(new Set(walkers.map((t) => `${t.x},${t.y}`)).size, walkers.length);
  LANES.forEach((lane, k) => assert.equal(u.sector.filter((s) => s.id === tagOf(k)).length, 1, lane.name));
});

test("only the door lane has a line monsters may use, one on either side", () => {
  const doors = parseUdmf(buildLanesMap().textmap()).linedef.filter((l) => l.special);
  assert.equal(doors.length, 2 * LANES.filter((l) => l.door).length);
  for (const l of doors) assert.equal(l.monsteractivate, true);
});

test("the walkers carry the flag asked for, and each lane a counter that reads -1 until the count", () => {
  const text = buildLanesWad().toString("latin1");
  assert.equal((text.match(/\+FUA_SMARTCHASE/g) || []).length, Object.keys(WALKERS).length);
  assert.doesNotMatch(buildLanesWad("").toString("latin1"), /SMARTCHASE/);
  for (const lane of LANES) assert.match(text, new RegExp(`server int ${cvarOf(lane)} = -1;`));
  assert.equal(SIDES[0].launchCvars.sv_fua_smartchase, 1);
  assert.ok(COUNT_AFTER_TICS > 0);
  // [Doruk-Aksoy] The scenario's walkers never stop to attack; the bench's do and are counted.
  assert.doesNotMatch(text, /Missile:/);
  assert.match(buildLanesWad("", { attacks: true }).toString("latin1"), /Missile:/);
});

test("a lane over its ceiling fails by name, and one never counted fails too", () => {
  const cup = COUNTERS[1];
  assert.equal(judgeCounter("MAP01", `"zx_lane_cup" is "0"`, cup).failed, 0);
  assert.match(judgeCounter("MAP01", `"zx_lane_cup" is "${cup.ceiling + 1}"`, cup).line, /FAIL MAP01 cup walkers still out/);
  assert.equal(judgeCounter("MAP01", `"zx_lane_cup" is "-1"`, cup).failed, 1);
});
