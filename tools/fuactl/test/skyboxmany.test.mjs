import { test } from "node:test";
import assert from "node:assert/strict";
import { WEST_TID, EAST_TID, ROOMS, VANTAGES, BOXES, STRIP_ROOMS, STRIP_WIDTH, buildSkyboxManyMap, buildSkyboxFourMap, buildSkyboxManyWad } from "../scenarios/skyboxmany.mjs";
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

test("MAP02's four strips each pick their own skybox, west to east, each judged in its own box", () => {
  const { map, strips } = buildSkyboxFourMap();
  const pickers = map.things.filter((t) => t.type === THING.SkyPicker);
  assert.deepEqual(pickers.map((t) => [Math.floor(t.x / STRIP_WIDTH), t.arg0]), STRIP_ROOMS.map((r, k) => [k, r.tid]));
  assert.equal(new Set(strips).size, 4);
  assert.equal(map.lines.filter((l) => l.twosided).length, 3, "three seams between four strips");
  assert.equal(new Set(STRIP_ROOMS.map((r) => r.wall)).size, 4);
  assert.deepEqual(Object.values(BOXES.MAP02).map((b) => b.vantage), ["four", "four", "four", "four"]);
  assert.ok(VANTAGES.some((v) => v.name === "four"));
});

test("every vertex of both maps sits inside the +-32767 a map coordinate holds", () => {
  for (const { map } of [buildSkyboxManyMap(), buildSkyboxFourMap()])
    assert.deepEqual(map.vertices.filter((v) => Math.abs(v.x) > 32767 || Math.abs(v.y) > 32767), []);
});

test("skyboxmanyfail judges skyboxmany's boxes with the first view unmakeable on our side only", async () => {
  const { SIDES } = await import("../scenarios/skyboxmanyfail.mjs");
  assert.deepEqual(SIDES.map((s) => s.name), ["uz", "vk"]);
  assert.equal(SIDES[0].launchCvars, undefined);
  assert.equal(SIDES[1].launchCvars.fua_dg_skyportal_failview, 0);
});
