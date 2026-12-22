// [Doruk-Aksoy] The view fog template: its pk3 declares what the lanes and scripts name, and the judge's colour and picture helpers measure what its checks rely on.
import test from "node:test";
import assert from "node:assert/strict";
import { readPk3 } from "../src/udmf.mjs";
import { buildViewFogPk3, CURVES, LANES, DECORATE, GLDEFS, SCRIPTS, STRINGS, VANTAGES, BOX, SIDES, FOG, fogAmount, near, mixed, fogShareOf, rgbOf,
  changedPixels, maskDiff, shiftDiff } from "../scenarios/viewfog.mjs";

// [Doruk-Aksoy] A w x h picture from a colour function, as decodePNG gives one.
const frame = (w, h, at) => ({ w, h, channels: 3, data: Buffer.from(Array.from({ length: w * h }, (_, i) => at(i % w, Math.floor(i / w))).flat()) });

test("the pk3 holds both maps and every file DECORATE, MODELDEF and GLDEFS name", () => {
  const names = readPk3(buildViewFogPk3()).map((f) => f.name);
  for (const n of ["maps/MAP01.wad", "maps/MAP02.wad", "decorate.txt", "modeldef.txt", "gldefs.txt", "animdefs.txt", "shaders/cyan.fp", "shaders/yellow.fp", "models/cube.kvx"]) {
    assert.ok(names.includes(n), n);
  }
  for (const sprite of ["ZXTRA0", "ZXADA0", "ZXBRA0", "ZXHSA0", "ZXMTA0"]) assert.ok(names.includes(`sprites/${sprite}.png`), sprite);
});

test("every lane's actor is declared, has a vantage, and the material it names is in GLDEFS", () => {
  for (const lane of LANES) {
    assert.match(DECORATE, new RegExp(`Actor \\S+ ${lane.type}\\b`), lane.name);
    assert.ok(VANTAGES[lane.name], lane.name);
  }
  assert.ok(GLDEFS.includes(`fua_Material "${STRINGS[0]}"`));
  assert.deepEqual(SCRIPTS.filter((s) => s.number !== undefined).map((s) => s.number), [10, 11, 12, 13, 14, 15, 16, 17, 18, 19]);
});

test("every box lies inside the picture, and Vulkan runs in both SPIR-V modes", () => {
  for (const [name, [x0, y0, x1, y1]] of Object.entries(BOX)) assert.ok(x0 >= 0 && y0 >= 0 && x1 <= 1 && y1 <= 1 && x0 < x1 && y0 < y1, name);
  assert.deepEqual(SIDES.map((s) => s.cvars.fua_dg_spirv_optimize), [1, 0]);
});

test("each curve is none before start, all past end, and the engine's shape between", () => {
  for (const curve of Object.values(CURVES)) {
    assert.equal(fogAmount(curve, -0.5), 0);
    assert.equal(fogAmount(curve, 1.5), 1);
  }
  assert.equal(fogAmount(CURVES.linear, 0.25), 0.25);
  assert.equal(fogAmount(CURVES.smooth, 0.5), 0.5);
  assert.ok(Math.abs(fogAmount(CURVES.smooth, 0.25) - 0.15625) < 1e-9);
  assert.ok(Math.abs(fogAmount(CURVES.exp, 0.5) - 0.9 / 0.99) < 1e-9);
  assert.ok(Math.abs(fogAmount(CURVES.exp, 0.999999) - 1) < 1e-5);
});

test("colours mix toward the fog in linear light and compare within a tolerance", () => {
  assert.deepEqual(mixed([0, 0, 0], 1).map(Math.round), FOG);
  // [Doruk-Aksoy] Halfway from 100 to the fog's 0 is 100 * 0.5^(1/2.2) in linear light, not 50.
  const half = mixed([100, 100, 100], 0.5);
  assert.ok(Math.abs(half[1] - 100 * Math.pow(0.5, 1 / 2.2)) < 1e-9);
  assert.ok(half[0] > 177.5 && half[0] < 255);
  assert.ok(Math.abs(fogShareOf(half[1], 100) - 0.5) < 1e-9);
  assert.equal(fogShareOf(100, 100), 0);
  const s = { r: 10, g: 20, b: 30 };
  assert.deepEqual(rgbOf(s), [10, 20, 30]);
  assert.ok(near(s, [12, 18, 30], 2));
  assert.ok(!near(s, [10, 20, 33], 2));
});

test("changed pixels and their mean difference, and a picture shifted sideways", () => {
  const a = frame(4, 2, () => [0, 0, 0]);
  const b = frame(4, 2, (x, y) => (x === 1 && y === 0 ? [60, 0, 0] : [10, 0, 0]));
  assert.deepEqual(changedPixels(a, b), [[1, 0]]);
  assert.equal(maskDiff(a, b, [[1, 0]]), 20);
  assert.equal(maskDiff(a, b, []), 0);
  const ramp = frame(4, 1, (x) => [x * 30, 0, 0]);
  const moved = frame(4, 1, (x) => [Math.max(0, (x - 1) * 30), 0, 0]);
  assert.equal(shiftDiff(ramp, moved, 1, [0, 0, 0.5, 1]), 0);
  assert.equal(shiftDiff(ramp, moved, 0, [0, 0, 0.5, 1]), 5);
});
