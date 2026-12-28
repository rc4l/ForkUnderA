import { test } from "node:test";
import assert from "node:assert/strict";
import { COUNTERS, DOOR_CEILING, SIDES } from "../scenarios/smartchasestairs.mjs";
import { buildLanesMap, COUNTERS as LANES_COUNTERS, LANES, SIDES as LANES_SIDES, tidOf } from "../scenarios/smartchase.mjs";
import { parseUdmf } from "../src/udmf.mjs";

test("it is smartchase's run with the stairs cvar on too", () => {
  assert.equal(SIDES.length, LANES_SIDES.length);
  assert.deepEqual(SIDES[0].launchCvars, { ...LANES_SIDES[0].launchCvars, sv_fua_monsterstairs: 1 });
  assert.deepEqual(SIDES[0].commands, LANES_SIDES[0].commands);
  assert.equal(LANES_SIDES[0].launchCvars.sv_fua_monsterstairs, undefined);
});

test("only the door lane's ceiling is its own, under the count a shut door leaves", () => {
  const changed = COUNTERS.filter((c, k) => c.ceiling !== LANES_COUNTERS[k].ceiling);
  assert.deepEqual(changed.map((c) => [c.label.split(" ")[0], c.ceiling]), [["door", DOOR_CEILING]]);
  const lane = LANES.findIndex((l) => l.name === "door");
  const walkers = parseUdmf(buildLanesMap().textmap()).thing.filter((t) => t.id >= tidOf(lane, 0, 0) && t.id < tidOf(lane + 1, 0, 0));
  assert.equal(walkers.length, 12);
  assert.ok(DOOR_CEILING < walkers.length);
});
