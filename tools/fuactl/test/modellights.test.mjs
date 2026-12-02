import { test } from "node:test";
import assert from "node:assert/strict";
import { cubeObj, faceFacing, buildModelLightsPk3, redExcess, judgeFace, LIT_RED, DARK_RED, MAPS } from "../scenarios/modellights.mjs";

// [Doruk-Aksoy] Every face wound counter-clockwise from outside, so its vn and its winding agree and none is culled from the front.
test("the cube's faces wind with their normals", () => {
  const facing = faceFacing(cubeObj());
  assert.equal(facing.length, 6);
  assert.ok(facing.every((d) => d > 0), facing.join(", "));
});

test("the pk3 holds every map, both cubes and their model", () => {
  const text = buildModelLightsPk3().toString("latin1");
  const names = [...MAPS.map((m) => `maps/${m}.wad`), "models/zxcube.obj", "Model ZXLitCube", "Actor ZXLitCube 20300", "Model ZXWideCube", "Actor ZXWideCube 20301\n{\n  Radius 32"];
  for (const name of names) assert.ok(text.includes(name), name);
});

test("red excess is red less green over the box", () => {
  const frame = (rgb) => ({ w: 4, h: 4, channels: 3, data: Buffer.from(Array.from({ length: 16 }, () => rgb).flat()) });
  assert.equal(redExcess(frame([200, 100, 100]), [0, 0, 1, 1]), 100);
  assert.equal(redExcess(frame([90, 90, 90]), [0, 0, 1, 1]), 0);
});

// [Doruk-Aksoy] The far face (MAP01) fails when lit, the near one (MAP02) when not.
test("the far face must stay dark and the near one red", () => {
  assert.equal(judgeFace("x", "MAP01", DARK_RED - 1).failed, 0);
  assert.equal(judgeFace("x", "MAP01", DARK_RED + 20).failed, 1);
  assert.equal(judgeFace("x", "MAP02", LIT_RED + 1).failed, 0);
  assert.equal(judgeFace("x", "MAP02", 3).failed, 1);
});

// [Doruk-Aksoy] The wide cube's face toward the walled-off light (MAP03) fails when lit, and MAP04's lit face when not.
test("the walled-off face must stay dark and the wide cube's lit one red", () => {
  assert.equal(judgeFace("x", "MAP03", DARK_RED - 1).failed, 0);
  assert.equal(judgeFace("x", "MAP03", DARK_RED + 20).failed, 1);
  assert.match(judgeFace("x", "MAP03", 50).line, /past the wall/);
  assert.equal(judgeFace("x", "MAP04", LIT_RED + 1).failed, 0);
});
