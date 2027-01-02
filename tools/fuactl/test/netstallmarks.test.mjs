// [Kaori-Chani] The stalled client's effects: its stalls are past a second and under the 64 tics a
// client makes up, and the judge tells effects it never made and those made over.
import test from "node:test";
import assert from "node:assert/strict";
import { CONFIGS, MONSTERS, PERIOD, STALL_MS, buildStallMarksPk3, markFaults, marksOf }
  from "../scenarios/netstallmarks.mjs";

test("a stall is over 35 tics, under 64 and shorter than a loop", () => {
  const tics = STALL_MS * 35 / 1000;
  assert.ok((tics > 35) && (tics < 64) && (tics < PERIOD));
  assert.ok(Number.isInteger(PERIOD / MONSTERS));
  assert.deepEqual(CONFIGS.map((c) => !!c.threaded), [false, true]);
  assert.ok(buildStallMarksPk3().length > 1000);
});

test("the newest count is read, one number a monster", () => {
  assert.deepEqual(marksOf("zxmarks 1 2 3\nzxmarks 4 5 6"), [4, 5, 6]);
  assert.equal(marksOf("nothing"), null);
});

test("effects never made and made over are told apart, and a client with no count", () => {
  assert.deepEqual(markFaults([8, 9], [8, 9], 7), []);
  assert.deepEqual(markFaults([7, 10], [8, 9], 7),
    ["1 of 17 effects never made", "1 effects made over"]);
  assert.match(markFaults([2, 2], [2, 2], 7)[0], /made 2 effects.*under 7/);
  assert.deepEqual(markFaults(null, [1], 1), ["a client told no count"]);
});
