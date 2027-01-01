// [Doruk-Aksoy] passcrop's maps and judge, without an engine.
import { test } from "node:test";
import assert from "node:assert/strict";
import { CASES, buildPassCropWad, judgePassCrop } from "../scenarios/passcrop.mjs";

const want = { passes: 17, screens: 2 }, good = { passes: 17, screens: 1.4, changed: 0, noise: 0 };

test("every case builds its map and allows fewer screens than its passes drawn whole", () => {
  assert.ok(buildPassCropWad().length > 0);
  for (const [name, c] of Object.entries(CASES)) assert.ok(c.screens < c.passes, name);
});

test("only a frame drawn in part and pixel for pixel as drawn whole passes", () => {
  assert.equal(judgePassCrop("vk", good, want).failed, 0);
  assert.match(judgePassCrop("vk", { ...good, screens: null }, want).line, /^FAIL vk: the engine reports no share/);
  assert.match(judgePassCrop("vk", { ...good, passes: 1 }, want).line, /^FAIL vk: 1 passes.*fewer than the 17/);
  assert.match(judgePassCrop("vk", { ...good, screens: 17 }, want).line, /^FAIL vk: .*17\.00 screens, more than 2/);
  assert.match(judgePassCrop("vk", { ...good, changed: 9 }, want).line, /^FAIL vk: .*a pixel off by 9/);
  assert.equal(judgePassCrop("vk", { ...good, changed: 1, noise: 1 }, want).failed, 0);
});
