import { test } from "node:test";
import assert from "node:assert/strict";
import { MIDS, STEPS, FLATS, BOXES, VANTAGES, buildMap, buildTextureTransformsWad, flatKeys, screenAt, wallBox } from "../scenarios/texturetransforms.mjs";
import { readWad } from "../src/udmf.mjs";

test("the map carries every middle's, step's and flat's fractional and negative keys", () => {
  const text = buildMap().textmap();
  for (const keys of [...MIDS, ...STEPS]) for (const [k, v] of Object.entries(keys)) assert.match(text, new RegExp(`${k} = ${v}`));
  for (const t of FLATS) for (const plane of ["floor", "ceiling"]) for (const [k, v] of Object.entries(flatKeys(t, plane))) assert.match(text, new RegExp(`${k} = ${v}`));
  assert.match(text, /scalex_mid = -0\.6/);
  assert.match(text, /rotationfloor = 33\.3/);
});

test("a flat's keys take the plane's name", () => {
  assert.deepEqual(flatKeys({ rotation: 22.5, xscale: -1 }, "ceiling"), { rotationceiling: 22.5, xscaleceiling: -1 });
});

test("every pit wall is textured on both sides, so no engine closes the drop with the room's floor", () => {
  const m = buildMap();
  const pits = m.sectors.map((s, i) => [s, i]).filter(([s]) => s.heightfloor < 0).map(([, i]) => i);
  assert.equal(pits.length, FLATS.length);
  const pitSides = m.sides.filter((s) => pits.includes(s.sector));
  assert.equal(pitSides.length, 4 * FLATS.length);
  for (const s of pitSides) assert.equal(s.texturebottom, "STARTAN2");
});

test("the wad holds MAP01's map and every box names a vantage", () => {
  const names = readWad(buildTextureTransformsWad()).map((l) => l.name);
  assert.deepEqual(names.slice(0, 2), ["MAP01", "TEXTMAP"]);
  const vantages = new Set(VANTAGES.map((v) => v.name));
  for (const [name, b] of Object.entries(BOXES.MAP01)) {
    assert.ok(vantages.has(b.vantage), `${name} names ${b.vantage}`);
    assert.ok(b.box[0] < b.box[2] && b.box[1] < b.box[3], `${name}'s box is ordered`);
  }
});

test("a wall's box is where the frame shows it, mirrored when it faces south", () => {
  assert.deepEqual(screenAt(0, 0, 4), [0.5, 0.5]);
  const north = wallBox(640, 896, 0, 64, 636);
  const south = wallBox(640, 896, 0, 64, 636, true);
  assert.ok(north[0] < 0.5 && north[2] > 0.5);
  assert.deepEqual(south, north);
  const left = wallBox(0, 256, 0, 64, 636), mirrored = wallBox(0, 256, 0, 64, 636, true);
  assert.ok(left[2] < 0.5 && mirrored[0] > 0.5);
});
