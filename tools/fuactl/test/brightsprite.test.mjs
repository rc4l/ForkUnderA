import { test } from "node:test";
import assert from "node:assert/strict";
import { CANVAS, PATCH, patchRGB, brightmapRGB, brightSpriteLumps, buildBrightSpriteWad, BOXES } from "../scenarios/brightsprite.mjs";

test("the brightmap lights every other pair of the patch's columns and nothing off the patch", () => {
  const [cw, ch] = CANVAS;
  const rgb = brightmapRGB();
  assert.equal(rgb.length, cw * ch * 3);
  const lit = (x, y) => rgb[(y * cw + x) * 3] === 255;
  const y = PATCH.y + 10;
  assert.deepEqual([0, 1, 2, 3, 4, 5].map((i) => lit(PATCH.x + i, y)), [true, true, false, false, true, true]);
  assert.equal(lit(PATCH.x - 1, y), false);
  assert.equal(lit(PATCH.x, PATCH.y - 1), false);
  assert.equal(lit(PATCH.x, PATCH.y + PATCH.h), false);
});

test("the patch is a colour ramp across its columns", () => {
  const rgb = patchRGB();
  assert.equal(rgb.length, PATCH.w * PATCH.h * 3);
  assert.notDeepEqual([...rgb.subarray(0, 3)], [...rgb.subarray(3, 6)]);
});

test("the lumps hold the canvas sprite, its brightmap and its actor, and the wad adds the map", () => {
  assert.deepEqual(brightSpriteLumps().map((l) => l.name), ["TEXTURES", "GLDEFS", "DECORATE", "P_START", "ZXBSPIC", "P_END", "TX_START", "ZXBSMAP", "TX_END"]);
  const text = buildBrightSpriteWad().toString("latin1");
  for (const name of ["ZXBSA0", "ZXBrightStripes", "MAP01"]) assert.ok(text.includes(name), name);
  assert.deepEqual(Object.values(BOXES.MAP01).map((b) => b.pair), [["uz", "bindless"], ["uz", "per-material"]]);
});
