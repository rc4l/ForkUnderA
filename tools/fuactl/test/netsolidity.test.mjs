// [MGOOOOOO] netsolidity's steps on the way through a gate.
import test from "node:test";
import assert from "node:assert/strict";
import { stepsPast } from "../scenarios/netsolidity.mjs";

test("the shortest and longest step past the thing, and none where nobody came", () => {
  assert.deepEqual(stepsPast([100, 108, 116, 126], 100), [8, 10]);
  assert.deepEqual(stepsPast([100, 108, 100], 100), [-8, 8], "thrown back");
  assert.deepEqual(stepsPast([10, 18], 100), [NaN, NaN]);
});
