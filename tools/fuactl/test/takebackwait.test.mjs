import { test } from "node:test";
import assert from "node:assert/strict";
import { FRAMES_KEPT, judgeLaunch, judgeStep, STEPS } from "../scenarios/takebackwait.mjs";

test("a step passes with its tics and frames kept, and fails with either lost or a stall that did not take", () => {
  const step = STEPS[0];
  const good = { took: true, ticsPerSecond: 35, fps: step.fps };
  assert.equal(judgeStep("x", step, good).failed, 0);
  assert.match(judgeStep("x", step, { ...good, ticsPerSecond: 25 }).line, /^FAIL x: under 31 tics a second/);
  assert.match(judgeStep("x", step, { ...good, fps: step.fps * FRAMES_KEPT - 1 }).line, /^FAIL x: frames lost/);
  assert.match(judgeStep("x", step, { ...good, took: false }).line, /cannot slow its tics/);
  assert.equal(judgeStep("x", step, { took: true, ticsPerSecond: NaN, fps: NaN }).failed, 1);
});

test("one step's tics fit their slot and one's do not, each kept under what its tics allow", () => {
  assert.deepEqual(STEPS.map((s) => s.playsimUs < 1e6 / 35), [true, false]);
  for (const s of STEPS) assert.ok(s.least < Math.min(35, 1e6 / s.playsimUs));
  assert.equal(typeof judgeLaunch, "function");
});
