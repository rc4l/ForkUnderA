import { test } from "node:test";
import assert from "node:assert/strict";
import { WEST_TID, EAST_TID, ROOMS, VANTAGES, buildSkyboxManyMap, buildSkyboxManyWad } from "../scenarios/skyboxmany.mjs";
import { THING } from "../src/doomnums.mjs";

test("each half of the yard picks its own skybox, and the two skyboxes look nothing alike", () => {
  const { map, yard, east } = buildSkyboxManyMap();
  const pickers = map.things.filter((t) => t.type === THING.SkyPicker);
  assert.deepEqual(pickers.map((t) => [t.x < 512, t.arg0]), [[true, WEST_TID], [false, EAST_TID]]);
  const views = map.things.filter((t) => t.type === THING.SkyViewpoint).map((t) => t.id).sort();
  assert.deepEqual(views, [WEST_TID, EAST_TID]);
  assert.notEqual(yard, east);
  assert.ok(map.lines.some((l) => l.twosided), "the seam between the halves is a two-sided line");
  assert.notEqual(ROOMS[WEST_TID].wall, ROOMS[EAST_TID].wall);
  assert.notEqual(ROOMS[WEST_TID].sector.textureceiling, ROOMS[EAST_TID].sector.textureceiling);
  assert.equal(VANTAGES[0].at.x, 512);
  assert.ok(buildSkyboxManyWad().length > 0);
});

test("every vertex sits inside the +-32767 a map coordinate holds", () => {
  const { map } = buildSkyboxManyMap();
  assert.deepEqual(map.vertices.filter((v) => Math.abs(v.x) > 32767 || Math.abs(v.y) > 32767), []);
});
