// [MGOOOOOO] netweave's place of a missile between two reads.
import test from "node:test";
import assert from "node:assert/strict";
import { wayAt } from "../scenarios/netweave.mjs";

const rows = [{ x: 100, y: 0, z: 40 }, { x: 120, y: 10, z: 44 }, { x: 140, y: 0, z: 40 }];

test("the way at an x lies between the reads before and after it", () => {
  assert.deepEqual(wayAt(rows, 110), { y: 5, z: 42 });
  assert.deepEqual(wayAt(rows, 120), { y: 10, z: 44 });
});

test("past either end there is none", () => {
  assert.equal(wayAt(rows, 99), null);
  assert.equal(wayAt(rows, 141), null);
});
