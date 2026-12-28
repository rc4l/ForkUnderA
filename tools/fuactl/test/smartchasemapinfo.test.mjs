import { test } from "node:test";
import assert from "node:assert/strict";
import { countersOf, DOOR_LEAST, MAPINFO, MAPS, SIDES } from "../scenarios/smartchasemapinfo.mjs";
import { buildLanesWad, COUNTERS } from "../scenarios/smartchase.mjs";
import { judgeCounter } from "../src/template.mjs";

test("no walker has a flag and the server says nobody, so only MAPINFO can choose", () => {
  const text = buildLanesWad("", { maps: MAPS, mapinfo: MAPINFO }).toString("latin1");
  assert.doesNotMatch(text, /FUA_SMARTCHASE/);
  assert.equal(SIDES[0].launchCvars.sv_fua_smartchase, 0);
  assert.ok(text.includes(MAPINFO));
  for (const map of MAPS) assert.ok(text.includes(map));
});

test("the first map is held to the lanes' ceilings, the second to a door nobody finds", () => {
  assert.equal(countersOf("MAP01"), COUNTERS);
  const [plain, ...rest] = countersOf("MAP02");
  assert.equal(rest.length, 0);
  assert.equal(judgeCounter("MAP02", `"zx_lane_door" is "${DOOR_LEAST}"`, plain).failed, 0);
  assert.equal(judgeCounter("MAP02", `"zx_lane_door" is "0"`, plain).failed, 1);
  assert.equal(judgeCounter("MAP02", `"zx_lane_door" is "-1"`, plain).failed, 1);
});
