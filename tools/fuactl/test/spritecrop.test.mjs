import { test } from "node:test";
import assert from "node:assert/strict";
import { buildSpriteCropWad, parseSpriteCrops, judgeSpriteCrop } from "../scenarios/spritecrop.mjs";

const OK = { crops: 6, changed: 0, noise: 0 };

test("cropped sprites drawn with no pixel changed pass", () => {
  assert.equal(judgeSpriteCrop("x", OK).failed, 0);
  assert.equal(judgeSpriteCrop("x", { ...OK, changed: 2, noise: 2 }).failed, 0);
});

test("no crops, no count, or one pixel more changed than the frame repeats each fail", () => {
  assert.match(judgeSpriteCrop("x", { ...OK, crops: 0 }).line, /no sprite took a cropped texture/);
  assert.match(judgeSpriteCrop("x", { ...OK, crops: NaN }).line, /no sprite took a cropped texture/);
  assert.match(judgeSpriteCrop("x", { ...OK, changed: 1 }).line, /changed a pixel by 1 against 0/);
  assert.match(judgeSpriteCrop("x", { ...OK, changed: NaN }).line, /changed a pixel/);
});

test("the crop count is read from fua_dg_sprite_crops", () => {
  assert.equal(parseSpriteCrops("sprite crops: 12 materials, framed 3.1 MB, cropped 0.4 MB"), 12);
  assert.ok(Number.isNaN(parseSpriteCrops("")));
  assert.ok(Number.isNaN(parseSpriteCrops(undefined)));
});

test("the wad holds the canvas sprite, its actors and the map", () => {
  const text = buildSpriteCropWad().toString("latin1");
  for (const name of ["TEXTURES", "DECORATE", "MAP01", "ZXCRA0", "ZXCanvasRed", "ZXStillImp"]) assert.ok(text.includes(name), name);
});
