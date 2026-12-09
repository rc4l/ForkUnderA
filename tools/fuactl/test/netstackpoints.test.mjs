// [Kaori-Chani] The stack points scenario: its stacked rooms, its configs, and the judge of one
// row for each point on a machine.
import test from "node:test";
import assert from "node:assert/strict";
import { THING } from "../src/doomnums.mjs";
import { STACK_POINTS, STACK_DX, CONFIGS, buildStackMap, buildStackPk3, stackFaults }
  from "../scenarios/netstackpoints.mjs";

test("the map holds one of each stack point, both well inside the cull, and the starts", () => {
  const things = buildStackMap().things;
  const points = [THING.LowerStackLookOnly, THING.UpperStackLookOnly]
    .map((type) => things.filter((t) => t.type === type));
  assert.deepEqual(points.map((p) => p.map((t) => [t.x, t.y, t.id])),
    [[[64, 64, 7]], [[STACK_DX + 64, 64, 7]]]);
  assert.ok(STACK_DX + 64 < 4096 / 2, "the upper point is well inside fua_snap_cull_dist");
  assert.deepEqual(things.filter((t) => t.type >= 1 && t.type <= 4).map((t) => t.type),
    [1, 2, 3, 4]);
  assert.ok(buildStackPk3().toString("latin1").includes("maps/MAP01.wad"));
});

test("the configs are legacy, then level 3", () => {
  assert.deepEqual(CONFIGS.map((c) => c.name), ["legacy", "snap3"]);
  assert.deepEqual(CONFIGS.map((c) => c.serverCvars.fua_snap_nolegacy), [0, 3]);
});

test("stackFaults wants one row for each point, its own copy or a mirror", () => {
  const [lower, upper] = STACK_POINTS;
  const one = [{ c: lower, x: 64, y: 64 }, { c: upper, x: 1088, y: 64, mirror: 1 }];
  assert.deepEqual(stackFaults(one), []);
  const doubled = [...one, { c: lower, x: 64, y: 64, mirror: 1 }];
  assert.deepEqual(stackFaults(doubled), [`it lists 2 ${lower} rows, not 1`]);
  assert.deepEqual(stackFaults(undefined),
    [`it lists 0 ${lower} rows, not 1`, `it lists 0 ${upper} rows, not 1`]);
});
