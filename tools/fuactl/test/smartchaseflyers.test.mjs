import { test } from "node:test";
import assert from "node:assert/strict";
import { buildFlyersWad, COUNTERS, FLYERS, LANES, SPEC } from "../scenarios/smartchaseflyers.mjs";
import { buildLanesMap, cvarOf } from "../scenarios/smartchase.mjs";
import { judgeCounter } from "../src/template.mjs";
import { parseUdmf } from "../src/udmf.mjs";

const u = parseUdmf(buildLanesMap(SPEC).textmap());

test("every monster flies, and each lane has a counter that reads -1 until the count", () => {
  const text = buildFlyersWad().toString("latin1");
  assert.equal((text.match(/\+FLOAT \+NOGRAVITY/g) || []).length, Object.keys(FLYERS).length);
  for (const lane of LANES) assert.match(text, new RegExp(`server int ${cvarOf(lane)} = -1;`));
  assert.equal(u.thing.filter((t) => t.id).length, LANES.reduce((n, l) => n + SPEC.perKind * l.kinds.length, 0));
});

test("only the slit is lower than a flyer, and only one lane's opening blocks flyers", () => {
  const rooms = LANES.flatMap((l) => (l.parts || []).map(({ sector }) => [l.name, (sector.heightceiling ?? SPEC.ceiling) - sector.heightfloor]));
  assert.deepEqual(rooms.filter(([, room]) => room < 56).map(([name]) => name), ["slit"]);
  assert.equal(u.linedef.filter((l) => l.blockfloaters).length, 2);
});

test("a lane nobody can leave must keep everyone", () => {
  const slit = COUNTERS.find((c) => c.command === "zx_lane_slit"), all = 2 * SPEC.perKind;
  assert.equal(judgeCounter("MAP01", `"zx_lane_slit" is "${all}"`, slit).failed, 0);
  assert.equal(judgeCounter("MAP01", `"zx_lane_slit" is "${all - 1}"`, slit).failed, 1);
});
