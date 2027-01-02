// [Kaori-Chani] The stalled walk: a stall begins outside the solid band and its tics reach past the
// monster, and the judge tells a runner inside it from a walk that proves nothing.
import test from "node:test";
import assert from "node:assert/strict";
import { BAND, CONFIGS, POST_Y, STALL_FROM, STALL_MS, STOP_Y, buildStallWalkPk3, placesOf,
  walkFaults } from "../scenarios/netstallwalk.mjs";

test("the stall is over the 34 tics a client runs at once and begins out of the band", () => {
  assert.ok(STALL_MS > 34 * 1000 / 35);
  assert.ok((STALL_FROM[0] < STALL_FROM[1]) && (STALL_FROM[1] < POST_Y - BAND));
  assert.deepEqual(CONFIGS.map((c) => c.name), ["legacy", "snap3", "snap3threaded"]);
  assert.ok(buildStallWalkPk3().length > 1000);
});

test("places are the log's, a tic each", () => {
  assert.deepEqual(placesOf("zxwalk 65536\nother 3\nzxwalk -32768"), [1, -0.5]);
  assert.deepEqual(placesOf(undefined), []);
});

test("a walk that stops at the monster passes, and one into it is told", () => {
  const from = STALL_FROM[0] + 10;
  assert.deepEqual(walkFaults([0, from], [from + 30, STOP_Y - 1]), []);
  assert.match(walkFaults([0, from], [STOP_Y + 20, STOP_Y])[0], /went 20 units into it/);
});

test("a stall begun too near or a walk that ended short is an invalid fixture", () => {
  assert.match(walkFaults([STALL_FROM[1] + 1], [STOP_Y])[0], /fixture is invalid/);
  assert.match(walkFaults([], [STOP_Y])[0], /fixture is invalid/);
  assert.match(walkFaults([STALL_FROM[0]], [STOP_Y - 50])[0], /short of it.*invalid/);
});
