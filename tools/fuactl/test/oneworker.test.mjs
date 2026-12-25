import { test } from "node:test";
import assert from "node:assert/strict";
import { judgeLaunch, judgeStep, parseReport, STEPS } from "../scenarios/oneworker.mjs";

const report = (threaded, one, spells) => `game thread: ${threaded} tics on its own thread, 3 frames held, 9 calls asked of the main thread, ${one} tics beside one worker in ${spells} spells`;

test("the report's one-worker tics are read, and a binary without them reads null", () => {
  assert.deepEqual(parseReport(report(412, 70, 2)), { threaded: 412, one: 70, spells: 2 });
  assert.equal(parseReport("game thread: 412 tics on its own thread, 3 frames held, 9 calls asked of the main thread"), null);
  assert.equal(parseReport(undefined), null);
});

test("a step passes with every tic beside one worker, or none, as it should be", () => {
  const on = STEPS.find((s) => s.one), off = STEPS.find((s) => !s.one);
  const at = (threaded, one) => ({ threaded, one, spells: 1 });
  assert.equal(judgeStep("x", on, at(100, 10), at(130, 40)).failed, 0);
  assert.match(judgeStep("x", on, at(100, 10), at(130, 30)).line, /^FAIL x: .*20 of 30 tics/);
  assert.equal(judgeStep("x", off, at(100, 10), at(130, 10)).failed, 0);
  assert.equal(judgeStep("x", off, at(100, 10), at(130, 11)).failed, 1);
  assert.equal(judgeStep("x", off, at(100, 10), at(100, 10)).failed, 1);
  assert.match(judgeStep("x", off, null, at(1, 0)).line, /counts no tics/);
  assert.match(judgeStep("x", off, at(1, 0), null).line, /counts no tics/);
});

test("the steps cover a hitch, an overload, no room, room and the switch off", () => {
  assert.deepEqual(STEPS.map((s) => s.one), [false, true, true, false, false]);
  assert.equal(STEPS.filter((s) => s.hitch).length, 1);
  assert.equal(STEPS.at(-1).on, 0);
  assert.equal(typeof judgeLaunch, "function");
});
