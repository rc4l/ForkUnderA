import { test } from "node:test";
import assert from "node:assert/strict";
import { readPk3 } from "../src/udmf.mjs";
import { md3 } from "../src/quakemodel.mjs";
import { buildManySurfacesPk3, boardObj, boardMd3, skinName, colourOf, COLUMNS, ROWS } from "../scenarios/manysurfaces.mjs";

const COUNT = COLUMNS * ROWS;

// [Doruk-Aksoy] More surfaces than MD3_MAX_SURFACES in both files, each naming a skin the pk3 has, no two in one colour.
test("both boards have a surface per panel, more than 32, each with a skin of its own", () => {
  assert.ok(COUNT > 32);
  const files = Object.fromEntries(readPk3(buildManySurfacesPk3()).map((f) => [f.name, f.data]));
  const materials = [...boardObj().matchAll(/^usemtl (.+)$/gm)].map((m) => m[1]);
  assert.deepEqual(materials, Array.from({ length: COUNT }, (_, i) => skinName(i)));
  for (const s of materials) assert.ok(`models/${s}` in files, s);
  assert.equal(new Set(materials.map((_, i) => colourOf(i).join())).size, COUNT);
  const b = boardMd3();
  assert.equal(b.readInt32LE(84), COUNT);
  let at = b.readInt32LE(100);
  for (let i = 0; i < COUNT; i++) {
    assert.equal(b.toString("latin1", at, at + 4), "IDP3");
    const shader = at + b.readInt32LE(at + 92);
    assert.equal(b.toString("latin1", shader, shader + skinName(i).length), skinName(i));
    at += b.readInt32LE(at + 104);
  }
  assert.equal(at, b.length);
  assert.equal(b.readInt32LE(104), b.length);
});

// [Doruk-Aksoy] A frame's box holds every surface, and surfaces that disagree on their frames are refused.
test("md3 boxes a frame over all its surfaces and refuses mismatched ones", () => {
  const uvs = [[0, 0], [1, 0], [0, 1]], tris = [[0, 1, 2]];
  const one = { frames: [[[0, 0, 0], [1, 0, 0], [0, 1, 0]]], uvs, tris }, two = { frames: [[[0, 0, 7], [1, 0, 7], [0, 9, 7]]], uvs, tris };
  const b = md3({ surfaces: [one, two] });
  assert.deepEqual([0, 4, 8, 12, 16, 20].map((o) => b.readFloatLE(108 + o)), [0, 0, 0, 1, 9, 7]);
  assert.throws(() => md3({ surfaces: [one, { ...two, frames: [...two.frames, ...two.frames] }] }), /same keyframes/);
  assert.throws(() => md3({ surfaces: [] }), /same keyframes/);
  assert.throws(() => md3({ surfaces: [{ ...one, uvs: uvs.slice(1) }] }), /one position/);
});
