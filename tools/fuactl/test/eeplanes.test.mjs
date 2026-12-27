// [Doruk-Aksoy] eeplanes' maps, without an engine.
import { test } from "node:test";
import assert from "node:assert/strict";
import { buildEEPlaneMap, TAG, PLANE, HORIZON, ORIGINS, EXPECT, VANTAGES, LOOKS, judgeBox, judgeKept, SAME } from "../scenarios/eeplanes.mjs";

test("each map's origin sets its type on both of the yard's planes, and the north wall copies it", () => {
  for (const type of [PLANE, HORIZON]) {
    const text = buildEEPlaneMap(type).textmap();
    assert.match(text, new RegExp(`special = 57;[^}]*arg0 = ${TAG};[^}]*arg1 = ${type};[^}]*arg2 = 2;`));
    assert.match(text, new RegExp(`special = 57;[^}]*arg1 = 5;[^}]*arg3 = ${TAG};`));
    assert.match(text, new RegExp(`id = ${TAG};`));
  }
});

test("the horizon's origin has a sky ceiling and a floor below the yard's, the plane's neither", () => {
  assert.equal(ORIGINS[HORIZON].textureceiling, "F_SKY1");
  assert.ok(ORIGINS[HORIZON].heightfloor < 0);
  assert.notEqual(ORIGINS[PLANE].textureceiling, "F_SKY1");
});

test("every box names a vantage and a look", () => {
  for (const boxes of Object.values(EXPECT)) for (const [v, , , look] of boxes) { assert.ok(VANTAGES[v]); assert.ok(LOOKS[look]); }
});

// [Doruk-Aksoy] The colours measured on the build that draws them, and on the yard's own flats and wall the old build drew.
test("each look takes its origin flat's colour and refuses the yard's own", () => {
  assert.ok(LOOKS.flat14({ r: 0, g: 0, b: 86 }));
  assert.ok(LOOKS.grass({ r: 37, g: 39, b: 23 }));
  assert.ok(LOOKS.sky({ r: 70, g: 52, b: 28 }));
  for (const old of [{ r: 41, g: 41, b: 41 }, { r: 55, g: 53, b: 51 }, { r: 48, g: 42, b: 37 }, { r: 0, g: 0, b: 0 }])
    for (const look of Object.values(LOOKS)) assert.equal(look(old), false);
});

test("a box or save that fails says so", () => {
  assert.equal(judgeBox("t", "ceiling", "flat14", { r: 0, g: 0, b: 86 }).failed, 0);
  assert.match(judgeBox("t", "ceiling", "flat14", { r: 41, g: 41, b: 41 }).line, /not flat14 \(rgb 41,41,41\)/);
  assert.match(judgeBox("t", "floor", "grass", null).line, /no picture/);
  assert.equal(judgeKept("t", 0).failed, 0);
  assert.match(judgeKept("t", SAME + 1).line, /differently after the save/);
  assert.match(judgeKept("t", null).line, /not taken/);
});

test("neteeplanes finds the yard, origin and wall, and faults a machine naming another slot or a slot from elsewhere", async () => {
  const { YARD, ORIGIN, WALL_LINE, planeFaults } = await import("../scenarios/neteeplanes.mjs");
  assert.equal(YARD, 0);
  assert.equal(ORIGIN, 1);
  assert.ok(WALL_LINE >= 0);
  const rows = { 2: { type: 4, origin: ORIGIN } };
  const server = { floor: 2, ceiling: 2, wall: 2 };
  assert.deepEqual(planeFaults({ ...server, rows }, server), []);
  assert.match(planeFaults({ ...server, wall: -1, rows }, server).join(";"), /wall names slot -1, not the server's 2/);
  assert.match(planeFaults({ ...server, rows: { 2: { type: 2, origin: ORIGIN } } }, server).join(";"), /type 2, not an EE/);
  assert.match(planeFaults({ ...server, rows: { 2: { type: 5, origin: 0 } } }, server).join(";"), /opens onto sector 0/);
});
