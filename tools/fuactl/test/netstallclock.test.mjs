// [Kaori-Chani] The stalled client's clock: its stall is far past the 64 tics a client makes up and
// outlasts the freeze, and the judge tells effects off their time and a monster that made none.
import test from "node:test";
import assert from "node:assert/strict";
import { CONFIGS, FREEZE_TICS, LEAD, MONSTERS, PERIOD, SLACK, STALL_MS, WATCH_TICS,
  buildStallClockPk3, clockFaults } from "../scenarios/netstallclock.mjs";

const all = (v) => Array(MONSTERS).fill(v);

test("the stall is past 64 tics and the freeze ends well inside it", () => {
  const tics = STALL_MS * 35 / 1000;
  assert.ok((tics > 3 * 64) && (FREEZE_TICS - LEAD > 64) && (FREEZE_TICS - LEAD < tics - 64));
  assert.ok((WATCH_TICS > 3 * PERIOD) && (SLACK < 20));
  assert.ok(Number.isInteger(PERIOD / MONSTERS));
  assert.deepEqual(CONFIGS.map((c) => !!c.threaded), [false, true]);
  assert.ok(buildStallClockPk3().length > 1000);
});

test("effects at the other client's time pass and those outside the watch don't count", () => {
  assert.deepEqual(clockFaults(all([5000, 12100, 14600]), all([1000, 12000]), 10000, 14500), []);
});

test("effects off their time and a monster with none are told", () => {
  const stalled = all([12000]);
  stalled[1] = [12600, 15200];
  stalled[2] = [5000];
  assert.deepEqual(clockFaults(stalled, all([12000, 14571]), 10000, 20000),
    ["monster 1's effects were 21, 22 tics off", "monster 2 made no effect after the stall"]);
  assert.match(clockFaults(all([12000]), all([]), 0, 20000)[0], /Infinity/);
});
