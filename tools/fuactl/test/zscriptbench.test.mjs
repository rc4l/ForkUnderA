import { test } from "node:test";
import assert from "node:assert/strict";
import fs from "node:fs";
import path from "node:path";
import { benchReadings, benchFaults, gateLines, BENCH_DIR } from "../scenarios/zscriptbench.mjs";

test("a log's benchmark times become gate readings, prefixed and in milliseconds", () => {
  const { rows, done } = benchReadings("x\nzsbench loop 26.292\nzsbench calls 1.5\nzsbench done\n", "jit.");
  assert.deepEqual(rows, [
    { name: "jit.loop", unit: "ms", available: true, p50: 26.292, p99: 26.292 },
    { name: "jit.calls", unit: "ms", available: true, p50: 1.5, p99: 1.5 },
  ]);
  assert.equal(done, true);
});

test("a run that never finished or computed a wrong result is a fault", () => {
  assert.deepEqual(benchFaults(benchReadings("zsbench loop -3.0")), ["the benchmarks never logged zsbench done", "loop computed a wrong result"]);
  assert.deepEqual(benchFaults(benchReadings("zsbench loop 3.0\nzsbench done")), []);
});

test("the gate says where a first baseline went, or how the readings compare", () => {
  assert.deepEqual(gateLines({ saved: "b.json" }), ["baseline saved to b.json"]);
  assert.deepEqual(gateLines({ rows: [] }), ["(no change)"]);
});

test("the benchmark mod prints every benchmark it runs", () => {
  const zs = fs.readFileSync(path.join(BENCH_DIR, "zscript.zs"), "utf8");
  const reported = [...zs.matchAll(/Report\("(\w+)"/g)].map((m) => m[1]);
  assert.ok(reported.length >= 8);
  assert.ok(/zsbench done/.test(zs));
});
