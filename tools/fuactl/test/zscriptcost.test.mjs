// [rc4l] The no-ZSCRIPT cost gate: its map, which counters it reads, and its verdict.
import { test } from "node:test";
import assert from "node:assert/strict";
import { buildCostWad, costReadings, judgeCost, COST_COUNTERS } from "../scenarios/zscriptcost.mjs";

test("the map holds the player and a grid of imps", () => {
  const text = buildCostWad({ columns: 3, rows: 2, spacing: 96 }).toString("latin1");
  assert.equal((text.match(/type = 3001;/g) || []).length, 6);
  assert.equal((text.match(/type = 1;/g) || []).length, 1);
});

test("the readings are each counter's median over the reads, and a counter never read is unavailable", () => {
  const row = (name, p50) => ({ name, available: true, p50, p99: p50 });
  const runs = [[row("tic/playsim", 3), row("other", 9)], [row("tic/playsim", 1)], [row("tic/playsim", 2)]];
  const readings = costReadings(runs);
  assert.deepEqual(readings.map((r) => r.name), COST_COUNTERS);
  assert.equal(readings[0].p50, 2);
  assert.equal(readings[1].available, false);
});

test("the verdict fails a counter never read, then follows the gate", () => {
  const ok = [{ name: "tic/playsim", available: true, p50: 1.5 }];
  assert.equal(judgeCost("x", [{ name: "sim/thinkers", available: false }], { pass: true }).failed, 1);
  assert.match(judgeCost("x", ok, { saved: "/b.json", pass: true }).line, /^PASS x: baseline saved to \/b\.json/);
  assert.equal(judgeCost("x", ok, { pass: true }).line, "PASS x: tic/playsim p50 1.500");
  assert.match(judgeCost("x", ok, { pass: false }).line, /^FAIL x: slower than the baseline/);
});
