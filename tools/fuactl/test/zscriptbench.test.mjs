import { test } from "node:test";
import assert from "node:assert/strict";
import fs from "node:fs";
import path from "node:path";
import { benchReadings, benchFaults, gateLines, headlessBenchExe, headlessRun, medianRuns, browserRun, BENCH_DIR, BENCH_PAGE } from "../scenarios/zscriptbench.mjs";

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
  const zs = fs.readFileSync(path.join(BENCH_DIR, "zscript", "bench.zs"), "utf8");
  const reported = [...zs.matchAll(/Report\("(\w+)"/g)].map((m) => m[1]);
  assert.ok(reported.length >= 8);
  assert.ok(/zsbench done/.test(zs));
});

test("the headless binary is found where a build of tests/ leaves it, or not at all", () => {
  const root = path.join("r");
  assert.equal(headlessBenchExe(root, (p) => p === path.join(root, "build-tests", "zandrox_tests_zscript")), path.join(root, "build-tests", "zandrox_tests_zscript"));
  assert.equal(headlessBenchExe(root, (p) => p.endsWith(".exe")), path.join(root, "build-tests", "Release", "zandrox_tests_zscript.exe"));
  assert.equal(headlessBenchExe(root, () => false), null);
});

test("a headless run reads the binary's output and faults a failed exit", () => {
  let seen;
  const run = (exe, args, opts) => { seen = { exe, args, bench: opts.env.ZS_BENCH }; return { status: 0, stdout: "zsbench loop 2.5\nzsbench done\n" }; };
  assert.deepEqual(headlessRun("t.exe", run), { rows: [{ name: "loop", unit: "ms", available: true, p50: 2.5, p99: 2.5 }], faults: [] });
  assert.deepEqual(seen, { exe: "t.exe", args: ["--gtest_filter=Bench.*"], bench: "1" });
  assert.deepEqual(headlessRun("t.exe", () => ({ status: 1, stdout: null })).faults, ["the headless benchmark exited 1", "the benchmarks never logged zsbench done"]);
});

test("runs combine as each benchmark's median and every run's faults", async () => {
  const runs = [[3, []], [1, ["slow"]], [2, []]];
  let i = 0;
  const { readings, faults } = await medianRuns(3, async () => { const [ms, f] = runs[i++]; return { rows: [{ name: "loop", unit: "ms", available: true, p50: ms, p99: ms }], faults: f }; });
  assert.equal(readings[0].p50, 2);
  assert.deepEqual(faults, ["slow"]);
});

// [rc4l] The browser tools faked: a server that records its close, and a page whose console says what lines holds.
function fakeWeb(lines, seen) {
  return {
    serveLocally: async (dir) => { seen.dir = dir; return { origin: "http://local", server: { close: () => { seen.closed = true; } } }; },
    initFor: ({ wads }) => { seen.wads = wads.map((w) => w.name); return "init"; },
    smokeIn: (browser) => async (opt) => { seen.browser = browser; seen.url = opt.url; seen.until = opt.until; seen.init = opt.init; if (lines instanceof Error) throw lines; return { lines }; },
  };
}

test("a browser run serves the bench to the staged page and reads its console", async () => {
  const seen = {};
  const one = await browserRun("firefox", "dist", { web: fakeWeb(["zsbench loop 4.5", "other", "zsbench done"], seen) });
  assert.deepEqual(one, { rows: [{ name: "loop", unit: "ms", available: true, p50: 4.5, p99: 4.5 }], faults: [] });
  assert.deepEqual(seen, { dir: "dist", wads: [BENCH_PAGE.file], browser: "firefox", url: `http://local/?${BENCH_PAGE.query}`, until: "zsbench done", init: "init", closed: true });
});

test("a browser run whose page never finishes says so and still stops its server", async () => {
  const seen = {};
  assert.deepEqual((await browserRun("chrome", "dist", { web: fakeWeb([], seen) })).faults, ["the benchmarks never logged zsbench done"]);
  await assert.rejects(browserRun("chrome", "dist", { web: fakeWeb(new Error("no browser"), seen) }), /no browser/);
  assert.equal(seen.closed, true);
});
