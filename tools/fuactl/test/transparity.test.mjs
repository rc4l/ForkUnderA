import test from "node:test";
import assert from "node:assert/strict";
import { ACTORS, RUNS, buildTransPk3, readAlphas, judgeAlphas, modeConfig } from "../uzdoom/transparity.mjs";
import { decodePNGBytes, encodePNG } from "../src/pngcore.mjs";

test("judgeAlphas names each sprite whose alpha is more than the tolerance from UZDoom's", () => {
  assert.deepEqual(judgeAlphas([0.5, 1, 0.5, 1], [0.52, 0.97, 0.45, 1]), []);
  assert.deepEqual(judgeAlphas([0.5, 1, 0.5, 1], [0.5, 0.5, 0.5, 0.75]), [`${ACTORS[1].name} 0.50, UZDoom 1.00`, `${ACTORS[3].name} 0.75, UZDoom 1.00`]);
});

test("readAlphas reads each sprite's red quarter against the room beside it, and refuses a picture with the wrong count", () => {
  const w = 200, h = 100, rgb = Buffer.alloc(w * h * 3, 128);
  // [Doruk-Aksoy] Each sprite's top half red at its alpha over the grey room, its bottom half blue.
  const paint = (x0, x1, a) => {
    for (let y = 30; y < 60; y++) for (let x = x0; x < x1; x++)
      rgb.set(y < 45 ? [Math.round(128 + a * 127), Math.round(128 * (1 - a)), Math.round(128 * (1 - a))] : [Math.round(128 * (1 - a)), Math.round(128 * (1 - a)), Math.round(128 + a * 127)], (y * w + x) * 3);
  };
  paint(20, 40, 0.5); paint(70, 90, 1); paint(120, 140, 0.5); paint(165, 180, 0.75);
  const r = readAlphas(decodePNGBytes(encodePNG(w, h, rgb)));
  assert.deepEqual(r.alphas.map((a) => Math.round(a * 100) / 100), [0.5, 1, 0.5, 0.75]);
  paint(188, 196, 1);
  assert.match(readAlphas(decodePNGBytes(encodePNG(w, h, rgb))).fault, /^5 sprites, not 4/);
});

test("the pk3 flags the mod's actor unless told not to, patches the Lost Soul when asked, and the runs cover every mode", () => {
  const text = buildTransPk3().toString("latin1");
  for (const s of ["maps/MAP01.wad", "sprites/PLSSA0.png", "A_SpawnItemEx(\"PlasmaBall\"", "+ZDOOMTRANS", "actor ZxTransPlain", "actor ZxStillSoul : LostSoul"]) assert.ok(text.includes(s), s);
  assert.ok(!text.includes("dehacked.txt"));
  assert.ok(!buildTransPk3({ modFlag: false }).toString("latin1").includes("+ZDOOMTRANS"));
  assert.ok(buildTransPk3({ deh: true }).toString("latin1").includes("dehacked.txt"));
  assert.deepEqual([...new Set(RUNS.map((r) => r.mode))].sort(), [-1, 0, 1, 2, 3]);
});

test("each run's mode goes in a file the engines exec, negative ones included", () => {
  assert.equal(modeConfig(-1), "r_vanillatrans -1\n");
  assert.equal(modeConfig(3), "r_vanillatrans 3\n");
});
