// [MGOOOOOO] netviewmodel's red box before a blue wall.
import test from "node:test";
import assert from "node:assert/strict";
import { decodePNGBytes, solidPNG } from "../src/pngcore.mjs";
import { boxInView } from "../scenarios/netviewmodel.mjs";

test("the watched one's own model fills the middle of the view, the wall doesn't", () => {
  assert.equal(boxInView(decodePNGBytes(solidPNG([220, 40, 40], 64))), true);
  assert.equal(boxInView(decodePNGBytes(solidPNG([40, 40, 220], 64))), false);
});
