import { test } from "node:test";
import assert from "node:assert/strict";
import { CONFIGS, DEAR_PLAYSIM_US, DUE_CEILING, duePerStart, FILL_US, FRAME_CEILING_MS, judgeOwed, judgeSlowTics, judgeTakeBackFill, LIGHT_FILL_US, PLAYSIM_US, SLOW_FILL_US, SLOW_PLAYSIM_US, threadedOf } from "../scenarios/takebackfill.mjs";

test("the fill costs a DnD client's mirror pass and a frame of two fills and a tic is over the ceiling", () => {
  assert.equal(FILL_US, 13000);
  assert.ok((2 * FILL_US + PLAYSIM_US) / 1000 > FRAME_CEILING_MS);
  assert.ok((FILL_US + PLAYSIM_US) / 1000 < FRAME_CEILING_MS);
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

test("one fill a frame at the full rate passes, the inline share read beside", () => {
  const r = judgeTakeBackFill("x", { took: true, tics: 175, threaded: 155, seconds: 5, frameP95: 14 });
  assert.equal(r.failed, 0);
  assert.match(r.line, /^PASS x: 20 of 175 tics inline \(11%\), 35\.0 tics\/s, frames p95 14\.0 ms/);
});

test("frames paying two fills, a slow game, a stall that did not take or no count each fail it", () => {
  const ok = { took: true, tics: 175, threaded: 175, seconds: 5, frameP95: 14 };
  assert.match(judgeTakeBackFill("x", { ...ok, threaded: 88, frameP95: 31 }).line, /^FAIL x: frames p95 31\.0 ms \(87 of 175 tics inline \(50%\)/);
  assert.match(judgeTakeBackFill("x", { ...ok, frameP95: NaN }).line, /^FAIL x: frames p95 NaN/);
  assert.match(judgeTakeBackFill("x", { ...ok, tics: 100, threaded: 100 }).line, /20\.0 tics a second/);
  assert.match(judgeTakeBackFill("x", { ...ok, took: false }).line, /did not take/);
  assert.match(judgeTakeBackFill("x", { ...ok, threaded: NaN }).line, /no tics counted/);
  assert.match(judgeTakeBackFill("x", { ...ok, tics: 0 }).line, /no tics counted/);
});

test("the dear tic misses the 6 ms inline budget, beside a fill light enough to leave time to drain", () => {
  assert.ok(DEAR_PLAYSIM_US / 1000 > 6);
  assert.ok((DEAR_PLAYSIM_US + LIGHT_FILL_US) / 1000 < 1000 / 35 / 2);
  assert.equal(DUE_CEILING, 1.3);
});

test("duePerStart divides the tics due by the threaded starts, NaN with none", () => {
  const rows = [{ name: "handoff/backlog_tics", mean: 0.24 }, { name: "handoff/threaded_tics", mean: 0.12 }];
  assert.equal(duePerStart(rows), 2);
  assert.ok(Number.isNaN(duePerStart([{ name: "handoff/backlog_tics", mean: 0.2 }])));
  assert.ok(Number.isNaN(duePerStart([{ name: "handoff/backlog_tics", mean: 0 }, { name: "handoff/threaded_tics", mean: 0 }])));
});

test("a backlog drained passes and a tic owed for good fails", () => {
  assert.match(judgeOwed("x", { duePer: 1.0 }).line, /^PASS x: 1\.00 tics due a threaded start with 9 ms tics/);
  assert.match(judgeOwed("x", { duePer: 2.0 }).line, /^FAIL x: a tic owed for good after the hitch, 2\.00/);
  assert.match(judgeOwed("x", { duePer: NaN }).line, /no threaded tics counted/);
});

test("tics too slow to catch up pass once their catch-up holds and fail on a binary that never holds one", () => {
  assert.ok(SLOW_PLAYSIM_US + SLOW_FILL_US > 1e6 / 35, "the tic and its fill overrun a slot, so a tic stays owed");
  assert.match(judgeSlowTics("x", { held: 0.08, duePer: 2.1 }).line, /^PASS x: 0\.08 owed tics held a frame, 2\.10 tics due a threaded start with 26 ms tics and 5 ms fills/);
  assert.equal(judgeSlowTics("x", { held: 0.08, duePer: 2.1 }).failed, 0);
  assert.match(judgeSlowTics("x", { held: NaN, duePer: 2.1 }).line, /^FAIL x: a catch-up that gains nothing never held, NaN/);
  assert.equal(judgeSlowTics("x", { held: 0, duePer: 2.1 }).failed, 1);
});
