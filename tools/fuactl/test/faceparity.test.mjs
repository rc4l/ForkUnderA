import test from "node:test";
import assert from "node:assert/strict";
import { ACTORS, RUNS, REFERENCE, buildFacePk3, readFaces, judgeFaces } from "../uzdoom/faceparity.mjs";
import { decodePNGBytes, encodePNG } from "../src/pngcore.mjs";

test("judgeFaces names each sprite whose width is more than the tolerance from UZDoom's", () => {
  const uz = [1.25, 1, 1, 1.175, 1.25];
  assert.deepEqual(judgeFaces(uz, [1.26, 1, 1, 1.18, 1.24]), []);
  assert.deepEqual(judgeFaces(uz, [1, 1, 1, 1.175, 1.25]), [`${ACTORS[0].cls} 1.000, UZDoom 1.250`]);
});

test("readFaces measures each sprite's width over the middle one's, and refuses a picture with the wrong count", () => {
  const w = 200, h = 100, rgb = Buffer.alloc(w * h * 3, 128);
  const paint = (x0, x1) => { for (let y = 30; y < 60; y++) for (let x = x0; x < x1; x++) rgb.set([255, 0, 0], (y * w + x) * 3); };
  [[10, 25], [40, 50], [80, 90], [120, 132], [160, 172]].forEach(([a, b]) => paint(a, b));
  const r = readFaces(decodePNGBytes(encodePNG(w, h, rgb)));
  assert.deepEqual(r.widths, [1.5, 1, 1, 1.2, 1.2]);
  assert.equal(REFERENCE, 2);
  paint(181, 190);
  assert.match(readFaces(decodePNGBytes(encodePNG(w, h, rgb))).fault, /^6 sprites, not 5/);
});

test("the pk3 carries both flags, which --no-flags leaves out, and each run names its settings on both engines", () => {
  const text = buildFacePk3().toString("latin1");
  for (const s of ["maps/MAP01.wad", "sprites/ZXQDA0.png", "+BILLBOARDFACECAMERA", "+BILLBOARDNOFACECAMERA"]) assert.ok(text.includes(s), s);
  assert.ok(!buildFacePk3({ flags: false }).toString("latin1").includes("+BILLBOARD"));
  assert.deepEqual(RUNS.map((r) => Object.keys(r.uzdoom).length), [0, 1, 2]);
  assert.equal(RUNS[2].ours.r_force_cambbpref, 1);
});
