import { test } from "node:test";
import assert from "node:assert/strict";
import { BAYS, BOXES, VANTAGES, PART_BOXES, SLOPED_PART_BOXES, buildMap, buildUdmfSideColorsWad } from "../scenarios/udmfsidecolors.mjs";
import { bayX } from "../scenarios/udmfcolors.mjs";
import { readWad } from "../src/udmf.mjs";

// [Doruk-Aksoy] The side facing out of a bay's block on its south edge, the one the vantage sees.
const faceOf = (m, i) => {
  const block = m.sectors.findIndex((s, n) => n >= BAYS.length && m.lines.some((l) => m.sides[l.sidefront].sector === n
    && m.vertices[l.v1].x > bayX(i) && m.vertices[l.v1].x < bayX(i) + 256));
  const line = m.lines.find((l) => m.sides[l.sidefront].sector === block && m.vertices[l.v1].y === m.vertices[l.v2].y
    && m.vertices[l.v1].y === Math.min(...m.lines.filter((k) => m.sides[k.sidefront].sector === block).map((k) => m.vertices[k.v1].y)));
  return m.sides[line.sideback];
};

test("each bay's room carries only its sector colours and its block's face only its side keys", () => {
  const m = buildMap();
  BAYS.forEach(({ room, side }, i) => {
    for (const [k, v] of Object.entries(room)) assert.equal(m.sectors[i][k], v);
    for (const k of Object.keys(m.sectors[i])) if (k.startsWith("color")) assert.ok(k in room, `bay ${i} has only its own ${k}`);
    const face = faceOf(m, i);
    for (const [k, v] of Object.entries(side)) assert.equal(face[k], v, `bay ${i} face ${k}`);
    assert.equal(face.texturetop, "STARTAN2");
    assert.equal(face.texturemiddle, "STARTAN2");
    assert.equal(face.texturebottom, "STARTAN2");
  });
  const others = m.sides.filter((s) => !BAYS.some((_, i) => s === faceOf(m, i)));
  for (const s of others) for (const k of Object.keys(s)) assert.ok(!/color|gradient/.test(k), `only a face carries ${k}`);
});

test("keys keep the order they are written in, so useowncolors_top = false follows the colours it turns off", () => {
  const text = buildMap().textmap();
  const at = (k) => text.indexOf(`${k} = `);
  assert.ok(at("uppercolor_top") >= 0 && at("useowncolors_top") > at("lowercolor_top"));
  assert.match(text, /clampgradient_mid = true/);
  assert.match(text, /useowncolors_top = false/);
});

test("the sloped bay's block ceiling slopes across it and the rest stay level", () => {
  const m = buildMap();
  const sloped = m.sectors.filter((s) => "ceilingplane_a" in s);
  assert.equal(sloped.length, 1);
  const p = sloped[0], mid = bayX(BAYS.length - 1) + 128;
  const z = (x) => -(p.ceilingplane_a * x + p.ceilingplane_d) / p.ceilingplane_c;
  assert.ok(Math.abs(z(mid) - 136) < 1e-6);
  assert.ok(Math.abs(z(mid + 96) - z(mid - 96) - 32) < 1e-6);
});

test("the wad holds MAP01 and every box names a vantage, ordered, inside the frame, a part's box above the one below it", () => {
  const names = readWad(buildUdmfSideColorsWad()).map((l) => l.name);
  assert.deepEqual(names.slice(0, 2), ["MAP01", "TEXTMAP"]);
  const vantages = new Set(VANTAGES.map((v) => v.name));
  assert.equal(Object.keys(BOXES.MAP01).length, BAYS.length * 3);
  for (const [name, b] of Object.entries(BOXES.MAP01)) {
    assert.ok(vantages.has(b.vantage), `${name} names ${b.vantage}`);
    assert.ok(b.box[0] < b.box[2] && b.box[1] < b.box[3], `${name}'s box is ordered`);
    assert.ok(b.box.every((f) => f >= 0 && f <= 1), `${name}'s box is in the frame`);
  }
  for (const boxes of [PART_BOXES, SLOPED_PART_BOXES]) {
    assert.ok(boxes.top[3] <= boxes.mid[1]);
    assert.ok(boxes.mid[3] <= boxes.bottom[1]);
  }
  assert.ok(SLOPED_PART_BOXES.top[3] < PART_BOXES.top[3]);
  assert.ok(SLOPED_PART_BOXES.mid[1] > PART_BOXES.mid[1]);
});
