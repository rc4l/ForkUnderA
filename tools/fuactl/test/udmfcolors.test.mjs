import { test } from "node:test";
import assert from "node:assert/strict";
import { BAYS, BOXES, VANTAGES, COLUMN_BOX, WALL_BOX, bayX, buildMap, buildUdmfColorsWad, screenAt, spanBox } from "../scenarios/udmfcolors.mjs";
import { readWad } from "../src/udmf.mjs";

test("each bay's sector carries its colour keys as integers and nothing else does", () => {
  const m = buildMap();
  assert.equal(m.sectors.length, BAYS.length);
  BAYS.forEach((keys, i) => {
    for (const [k, v] of Object.entries(keys)) assert.equal(m.sectors[i][k], v);
    for (const k of Object.keys(m.sectors[i])) if (k.startsWith("color")) assert.ok(k in keys, `bay ${i} has only its own ${k}`);
  });
  assert.match(m.textmap(), /color_walltop = 16744448/);
  assert.match(m.textmap(), /coloradd_sprites = 64/);
});

test("every bay is closed, with a column inside it and the start in the first", () => {
  const m = buildMap();
  BAYS.forEach((_, i) => assert.equal(m.sides.filter((s) => s.sector === i).length, 4));
  const columns = m.things.filter((t) => t.type === 48);
  assert.equal(columns.length, BAYS.length);
  columns.forEach((t, i) => assert.ok(t.x > bayX(i) && t.x < bayX(i) + 256));
  const start = m.things.find((t) => t.type === 1);
  assert.ok(start.x > bayX(0) && start.x < bayX(0) + 256);
});

test("the wad holds MAP01 and every box names a vantage, ordered and inside the frame", () => {
  const names = readWad(buildUdmfColorsWad()).map((l) => l.name);
  assert.deepEqual(names.slice(0, 2), ["MAP01", "TEXTMAP"]);
  const vantages = new Set(VANTAGES.map((v) => v.name));
  for (const [name, b] of Object.entries(BOXES.MAP01)) {
    assert.ok(vantages.has(b.vantage), `${name} names ${b.vantage}`);
    assert.ok(b.box[0] < b.box[2] && b.box[1] < b.box[3], `${name}'s box is ordered`);
    assert.ok(b.box.every((f) => f >= 0 && f <= 1), `${name}'s box is in the frame`);
  }
});

test("a span's box is where the frame shows it, the column left of the wall's", () => {
  assert.deepEqual(screenAt(0, 0, 4), [0.5, 0.5]);
  const b = spanBox(-10, 10, 41 - 10, 41 + 10, 100);
  assert.ok(b[0] < 0.5 && b[2] > 0.5 && b[1] < 0.5 && b[3] > 0.5);
  assert.ok(COLUMN_BOX[2] < WALL_BOX[0]);
});

test("walls are judged by 16-pixel blocks and everything else by 4", () => {
  for (const [name, b] of Object.entries(BOXES.MAP01)) assert.equal(b.block, name.startsWith("wall") ? 16 : 4, name);
});
