import { test } from "node:test";
import assert from "node:assert/strict";
import { BAYS, BOXES, VANTAGES, buildMap, buildUdmfSkyWallsWad } from "../scenarios/udmfskywalls.mjs";
import { readWad } from "../src/udmf.mjs";

test("each bay's pillar carries its case's keys, on its lines or its sector", () => {
  const m = buildMap();
  const text = m.textmap();
  assert.match(text, /noskywalls = true/);
  assert.match(text, /drawfullheight = true/);
  const pillars = m.sectors.filter((s) => s.heightfloor === 256);
  assert.equal(pillars.length, BAYS.length);
  assert.equal(pillars.filter((s) => s.noskywalls).length, 1);
  assert.equal(m.lines.filter((l) => l.noskywalls).length, 8);
  assert.equal(m.lines.filter((l) => l.drawfullheight).length, 8);
});

test("every courtyard has a sky ceiling below its pillar's top", () => {
  const yards = buildMap().sectors.filter((s) => s.textureceiling === "F_SKY1");
  assert.equal(yards.length, BAYS.length);
  for (const y of yards) assert.ok(y.heightceiling < 256);
});

test("the wad holds MAP01, and every box names a bay's vantage and is ordered", () => {
  assert.deepEqual(readWad(buildUdmfSkyWallsWad()).map((l) => l.name).slice(0, 2), ["MAP01", "TEXTMAP"]);
  const vantages = new Set(VANTAGES.map((v) => v.name));
  assert.equal(Object.keys(BOXES.MAP01).length, 2 * BAYS.length);
  for (const [name, b] of Object.entries(BOXES.MAP01)) {
    assert.ok(vantages.has(b.vantage), `${name} names ${b.vantage}`);
    assert.ok(b.box[0] < b.box[2] && b.box[1] < b.box[3], `${name}'s box is ordered`);
  }
});
