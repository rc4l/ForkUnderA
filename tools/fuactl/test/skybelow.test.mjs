import test from "node:test";
import assert from "node:assert/strict";
import { BOXES, RAISE, SKIES, VANTAGES, buildSkyBelowMap, buildSkyBelowWad } from "../scenarios/skybelow.mjs";

test("each map has sky under the player and a raised sky in the second room", () => {
  for (const map of Object.keys(SKIES)) {
    const m = buildSkyBelowMap(map);
    assert.ok(m.sectors.every((s) => s.texturefloor === "F_SKY1" && s.textureceiling === "F_SKY1"));
    const line = m.lines.find((l) => l.special === 190);
    assert.equal(line.arg0, m.sectors[1].id);
    assert.equal(m.sides[line.sidefront].texturetop, `T${map}`);
    assert.equal(m.sides[line.sidefront].offsety, RAISE);
  }
});

test("the wad names every sky's height, and only the last is a double sky", () => {
  const text = buildSkyBelowWad().toString("latin1");
  for (const [map, height] of Object.entries(SKIES)) assert.ok(text.includes(`texture T${map}, 256, ${height}`));
  assert.equal(text.match(/doublesky/g).length, 1);
});

test("every view of every map is judged", () => {
  assert.deepEqual(Object.keys(BOXES), Object.keys(SKIES));
  for (const boxes of Object.values(BOXES)) assert.deepEqual(Object.keys(boxes), VANTAGES.map((v) => v.name));
});
