// [Doruk-Aksoy] skyboxstack's maps, without an engine.
import { test } from "node:test";
import assert from "node:assert/strict";
import { buildSkyboxStackMap, CASES, LEVELS, LEVEL_HEIGHT, VANTAGES, BOXES, SKY_X, DX, SIZE } from "../scenarios/skyboxstack.mjs";
import { THING } from "../src/doomnums.mjs";

const levelAt = (x) => (x >= SKY_X ? Math.floor((x - SKY_X) / DX) : -1);
const anchors = (m, type) => new Map(m.things.filter((t) => t.type === type).map((t) => [t.id, t]));

test("each room of the skybox opens onto the next by an anchor pair, the lower one in the lower room", () => {
  for (const c of Object.values(CASES)) {
    const m = buildSkyboxStackMap(c), lower = anchors(m, THING.LowerStackLookOnly), upper = anchors(m, THING.UpperStackLookOnly);
    for (let i = 1; i < (c.levels ?? 2); i++) {
      const [low, high] = c.up ? [i - 1, i] : [i, i - 1];
      assert.equal(levelAt(lower.get(10 + i).x), low);
      assert.equal(levelAt(upper.get(10 + i).x), high);
    }
  }
});

test("a room's anchors stand the same place in both rooms, so the view through them is not shifted", () => {
  for (const c of Object.values(CASES)) {
    const m = buildSkyboxStackMap(c), upper = anchors(m, THING.UpperStackLookOnly);
    for (const [tid, low] of anchors(m, THING.LowerStackLookOnly)) assert.equal(Math.abs(upper.get(tid).x - low.x), DX);
  }
});

test("the skybox's rooms share a plane and look nothing alike", () => {
  const rooms = buildSkyboxStackMap({ levels: 3 }).sectors.slice(-3);
  for (let i = 1; i < rooms.length; i++) assert.equal(rooms[i].heightceiling, rooms[i - 1].heightfloor);
  assert.equal(rooms[0].heightceiling - rooms[0].heightfloor, LEVEL_HEIGHT);
  assert.equal(new Set(LEVELS.map((l) => l.wall)).size, LEVELS.length);
});

test("only the open half's own ceiling is sky under the attic", () => {
  const skies = (attic) => buildSkyboxStackMap({ up: true, attic }).sectors.slice(0, 3).map((s) => s.textureceiling === "F_SKY1");
  assert.deepEqual(skies(true), [false, false, true]);
  assert.deepEqual(skies("half"), [false, true, true]);
});

test("each map is judged where it looks into its skybox's stack, from inside the player's room", () => {
  const pitch = Object.fromEntries(VANTAGES.map((v) => [v.name, v.at.pitch]));
  for (const [map, { up }] of Object.entries(CASES)) for (const { vantage } of Object.values(BOXES[map])) assert.equal(pitch[vantage] < 0, !!up);
  for (const { at } of VANTAGES) assert.ok(at.x > 0 && at.x < SIZE && at.y > 0 && at.y < 512);
});
