import { test } from "node:test";
import assert from "node:assert/strict";
import { BAYS, BOXES, VANTAGES, COLUMN_BOX, WALL_BOX, SLOPES, SLOPED_WALL_BOXES, TRANSFERS, bayX, buildMap, buildUdmfColorsWad, screenAt, slopeKeys, spanBox } from "../scenarios/udmfcolors.mjs";
import { readWad } from "../src/udmf.mjs";

test("each bay's sector carries its colour keys as integers and nothing else does", () => {
  const m = buildMap();
  assert.equal(m.sectors.length, BAYS.length + Object.keys(TRANSFERS).length);
  const bays = m.sectors.filter((s) => !("heightfloor" in s && s.heightfloor === 64));
  BAYS.forEach((keys, i) => {
    for (const [k, v] of Object.entries(keys)) assert.equal(bays[i][k], v);
    for (const k of Object.keys(bays[i])) if (k.startsWith("color")) assert.ok(k in keys, `bay ${i} has only its own ${k}`);
  });
  assert.match(m.textmap(), /color_walltop = 16744448/);
  assert.match(m.textmap(), /coloradd_sprites = 64/);
});

test("a transfer bay is tagged and its control sector, apart from every bay, carries the colours and a Transfer_Heights line to it", () => {
  const m = buildMap();
  for (const [i, t] of Object.entries(TRANSFERS)) {
    const control = m.sectors.findIndex((s) => s.heightfloor === t.control.heightfloor && s.color_floor === t.control.color_floor);
    assert.ok(control >= 0);
    for (const [k, v] of Object.entries(t.control)) assert.equal(m.sectors[control][k], v);
    const line = m.lines.find((l) => l.special === 209);
    assert.equal(line.arg0, t.tag);
    assert.equal(m.sides[line.sidefront].sector, control);
    const tagged = m.sectors.filter((s) => s.id === t.tag);
    assert.equal(tagged.length, 1);
    for (const [k, v] of Object.entries(BAYS[i])) assert.equal(tagged[0][k], v);
    assert.ok(m.vertices.filter((v) => v.y < 0).every((v) => v.x >= bayX(Number(i)) && v.x <= bayX(Number(i)) + 256));
  }
});

test("every bay is closed, with a column inside it and the start in the first", () => {
  const m = buildMap();
  const bayIndex = m.sectors.map((s, n) => n).filter((n) => m.sectors[n].heightfloor !== 64);
  BAYS.forEach((_, i) => assert.equal(m.sides.filter((s) => s.sector === bayIndex[i]).length, 4));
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

test("a sloped bay's plane is height + rise * (x - its middle), its normal into the bay", () => {
  const m = buildMap();
  for (const [i, s] of Object.entries(SLOPES)) {
    const sec = m.sectors[i], p = s.plane, mid = bayX(Number(i)) + 128;
    const zAt = (x) => -(sec[`${p}plane_a`] * x + sec[`${p}plane_d`]) / sec[`${p}plane_c`];
    assert.ok(Math.abs(zAt(mid) - s.height) < 1e-9);
    assert.ok(Math.abs(zAt(mid + 100) - (s.height + 100 * s.rise)) < 1e-9);
    assert.equal(Math.sign(sec[`${p}plane_c`]), p === "floor" ? 1 : -1);
    assert.ok(Math.abs(Math.hypot(sec[`${p}plane_a`], sec[`${p}plane_b`], sec[`${p}plane_c`]) - 1) < 1e-12);
    assert.equal(sec[`height${p}`], s.height);
  }
  assert.deepEqual(Object.keys(slopeKeys(6, SLOPES[6])).sort(), ["ceilingplane_a", "ceilingplane_b", "ceilingplane_c", "ceilingplane_d", "heightceiling"]);
});

test("a sloped bay's wall box is its own, below the ceiling's lowest or above the floor's highest", () => {
  for (const i of Object.keys(SLOPES)) assert.deepEqual(BOXES.MAP01[`wall${i}`].box, SLOPED_WALL_BOXES[i]);
  assert.ok(SLOPED_WALL_BOXES[6][1] > WALL_BOX[1] && SLOPED_WALL_BOXES[7][3] < WALL_BOX[3]);
  assert.deepEqual(BOXES.MAP01.wall0.box, WALL_BOX);
});

test("walls are judged by 16-pixel blocks and everything else by 4", () => {
  for (const [name, b] of Object.entries(BOXES.MAP01)) assert.equal(b.block, name.startsWith("wall") ? 16 : 4, name);
});
