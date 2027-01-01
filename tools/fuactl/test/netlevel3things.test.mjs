// [MGOOOOOO] netlevel3things' wait between a pad and its throw.
import test from "node:test";
import assert from "node:assert/strict";
import { PAD_AT, padDelay } from "../scenarios/netlevel3things.mjs";

const walk = (zs) => zs.map((z, i) => ({ tic: 50 + i, x: PAD_AT - 24 + 12 * i, z }));

test("the tics from the pad's edge to the throw", () => {
  assert.equal(padDelay(walk([0, 0, 0, 8]), PAD_AT, 5), 1);
  assert.equal(padDelay(walk([0, 0, 8, 16]), PAD_AT, 5), 0);
});

test("one who never came to the pad, or was never thrown, has none", () => {
  assert.equal(padDelay([{ tic: 1, x: PAD_AT - 90, z: 0 }], PAD_AT, 5), null);
  assert.equal(padDelay(walk([0, 0, 0, 0, 1]), PAD_AT, 5), null);
});
