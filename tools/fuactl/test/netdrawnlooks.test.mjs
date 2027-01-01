// [MGOOOOOO] netdrawnlooks' cells from left to right, and its measure of green.
import test from "node:test";
import assert from "node:assert/strict";
import { decodePNGBytes, solidPNG } from "../src/pngcore.mjs";
import { CELLS, cellY, greener } from "../scenarios/netdrawnlooks.mjs";

test("the cells stand in a row about the eye, the first one leftmost", () => {
  const ys = CELLS.map((_, k) => cellY(k));
  assert.ok(ys.every((y, k) => k === 0 || y < ys[k - 1]));
  assert.equal(ys[0] + ys.at(-1), 2 * 512);
});

test("a lit foot reads as green, a burning one as red", () => {
  const middle = Math.floor(CELLS.length / 2), of = (rgb) => greener(decodePNGBytes(solidPNG(rgb, 256)), middle);
  assert.equal(of([20, 200, 40]), 180);
  assert.equal(of([200, 20, 40]), -180);
});
