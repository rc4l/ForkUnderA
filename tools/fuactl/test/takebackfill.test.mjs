import { test } from "node:test";
import assert from "node:assert/strict";
import { CONFIGS, FILL_US, INLINE_CEILING, judgeTakeBackFill, PLAYSIM_US, threadedOf } from "../scenarios/takebackfill.mjs";

test("the fill costs a DnD client's mirror pass and nearly every tic must stay threaded", () => {
  assert.equal(FILL_US, 13000);
  assert.equal(INLINE_CEILING, 0.05);
  // [Doruk-Aksoy] Two fills and an inline tic must outlast a 28.6 ms tic, and the tic fit the 6 ms inline budget.
  assert.ok((2 * FILL_US + PLAYSIM_US) / 1000 > 1000 / 35);
  assert.ok(PLAYSIM_US / 1000 < 6);
});

test("one level-3 client runs its tics on the game thread", () => {
  assert.equal(CONFIGS.length, 1);
  assert.equal(CONFIGS[0].serverCvars.fua_snap_nolegacy, 3);
  assert.equal(CONFIGS[0].clientCvars.fua_client_gamethread, 1);
});

test("threadedOf reads fua_gamethread_report and NaN from a binary without it", () => {
  assert.equal(threadedOf("game thread: 412 tics on its own thread, 3 frames held, 9 calls asked of the main thread"), 412);
  assert.ok(Number.isNaN(threadedOf("Unknown command \"fua_gamethread_report\"")));
  assert.ok(Number.isNaN(threadedOf(undefined)));
});

test("tics kept on the game thread at the full rate pass", () => {
  const r = judgeTakeBackFill("x", { took: true, tics: 175, threaded: 173, seconds: 5 });
  assert.equal(r.failed, 0);
  assert.match(r.line, /^PASS x: 2 of 175 tics inline, 35\.0 tics\/s/);
});

test("every other tic inline, a slow game, a stall that did not take or no count each fail it", () => {
  const ok = { took: true, tics: 175, threaded: 175, seconds: 5 };
  assert.match(judgeTakeBackFill("x", { ...ok, threaded: 108 }).line, /^FAIL x: 38% of tics inline/);
  assert.match(judgeTakeBackFill("x", { ...ok, tics: 100, threaded: 100 }).line, /20\.0 tics a second/);
  assert.match(judgeTakeBackFill("x", { ...ok, took: false }).line, /did not take/);
  assert.match(judgeTakeBackFill("x", { ...ok, threaded: NaN }).line, /no tics counted/);
  assert.match(judgeTakeBackFill("x", { ...ok, tics: 0 }).line, /no tics counted/);
});
