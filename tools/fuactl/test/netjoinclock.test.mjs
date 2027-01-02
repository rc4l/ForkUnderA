// [Kaori-Chani] The joiner's clock: the spawn frame is longer than any record's age in the loop and
// the 8 tics a mirror's walk is given, and the judge tells effects off the server's and none made.
import test from "node:test";
import assert from "node:assert/strict";
import { CONFIGS, PERIOD, SLACK, SPAWN_TICS, SPEEDS, WATCH_TICS, buildJoinClockPk3, joinFaults }
  from "../scenarios/netjoinclock.mjs";

const all = (v) => Array(SPEEDS.length).fill(v);

test("the spawn frame is past a loop and 8 tics, no lap of it, and both speeds are there", () => {
  assert.ok(SPAWN_TICS > PERIOD + 8);
  const lap = SPAWN_TICS % PERIOD;
  assert.ok((lap > SLACK) && (PERIOD - lap > SLACK) && (WATCH_TICS > 3 * PERIOD));
  assert.deepEqual([...new Set(SPEEDS)], [1, 2]);
  assert.deepEqual(CONFIGS.map((c) => !!c.threaded), [false, true]);
  assert.ok(buildJoinClockPk3().length > 1000);
});

test("effects at the server's time pass and those outside the watch don't count", () => {
  assert.deepEqual(joinFaults(all([5000, 12100, 14600]), all([1000, 12000]), 10000, 14500), []);
});

test("effects off the server's and a monster with none are told", () => {
  const joiner = all([12000]);
  joiner[1] = [12600, 15200];
  joiner[2] = [5000];
  assert.deepEqual(joinFaults(joiner, all([12000, 14571]), 10000, 20000),
    ["monster 1 at speed 2: effects 21, 22 tics off", "monster 2 at speed 1 made no effect"]);
});
