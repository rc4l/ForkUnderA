import { test } from "node:test";
import assert from "node:assert/strict";
import { judgeLaunch, judgeStep, parseReport, STEPS } from "../scenarios/oneworker.mjs";

const report = (threaded, one, spells, trials) => `game thread: ${threaded} tics on its own thread, 3 frames held, 9 calls asked of the main thread, ${one} tics beside one worker in ${spells} spells after ${trials} trials`;

test("the report's one-worker tics are read, and a binary without them reads null", () => {
  assert.deepEqual(parseReport(report(412, 70, 2, 3)), { threaded: 412, one: 70, spells: 2, trials: 3 });
  assert.equal(parseReport("game thread: 412 tics on its own thread, 3 frames held, 9 calls asked of the main thread"), null);
  assert.equal(parseReport(undefined), null);
});

test("a step passes with every tic beside one worker, or none, and with the trials it should take", () => {
  const on = STEPS.find((s) => s.one && s.trials === 1), off = STEPS.find((s) => !s.one && s.trials === 0);
  const at = (threaded, one, trials = 1) => ({ threaded, one, spells: 1, trials });
  assert.equal(judgeStep("x", on, at(1, 0, 0), at(100, 10), at(130, 40)).failed, 0);
  assert.match(judgeStep("x", on, at(1, 0, 0), at(100, 10), at(130, 30)).line, /^FAIL x: .*20 of 30 tics/);
  assert.match(judgeStep("x", on, at(1, 0, 1), at(100, 10), at(130, 40)).line, /^FAIL x: .* 0 trials/);
  assert.equal(judgeStep("x", off, at(1, 0), at(100, 10), at(130, 10)).failed, 0);
  assert.equal(judgeStep("x", off, at(1, 0), at(100, 10), at(130, 11)).failed, 1);
  assert.equal(judgeStep("x", off, at(1, 0), at(100, 10), at(100, 10)).failed, 1);
  assert.equal(judgeStep("x", off, at(1, 0, 0), at(100, 10), at(130, 10)).failed, 1);
  for (const gone of [[null, at(1, 0), at(1, 0)], [at(1, 0), null, at(1, 0)], [at(1, 0), at(1, 0), null]]) assert.match(judgeStep("x", off, ...gone).line, /counts no tics/);
});

test("the steps cover a hitch, a load one worker shortens, no room, room, one it does not and the switch off", () => {
  assert.deepEqual(STEPS.map((s) => s.one), [false, true, true, false, false, false]);
  assert.deepEqual(STEPS.map((s) => s.trials), [0, 1, 0, 0, 1, 0]);
  assert.equal(STEPS.filter((s) => s.hitch).length, 1);
  assert.equal(STEPS.at(-1).on, 0);
  assert.equal(typeof judgeLaunch, "function");
});
