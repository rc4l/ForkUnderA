// [rc4l] The ZScript interpreter's benchmarks (features/zscript/bench) on ours, in the headless test binary, in a browser on a staged web build, or with --uzdoom on a UZDoom build, gated against a saved baseline.
//
// usage:  node scenarios/zscriptbench.mjs [--headless [--exe PATH] | --browser chrome|firefox [--dir dist-web] | --uzdoom [--jit]] [--runs N] [--update]
import fs from "node:fs";
import path from "node:path";
import { spawnSync } from "node:child_process";
import { fileURLToPath } from "node:url";
import { pk3 } from "../src/udmf.mjs";
import { runScenarioIfMain, compareEachLaunch, isMain } from "../src/template.mjs";
import * as cap from "../src/capture.mjs";
import * as telemetry from "../src/telemetry.mjs";
import { trialFiles, playModInUzdoom, verdict, readLog } from "./zscripttrial.mjs";

export const BENCH_DIR = fileURLToPath(new URL("../../../src/zandronum/src/features/zscript/bench/", import.meta.url));
// [rc4l] The benchmarks run from the first ui tic and take well under a second each on an interpreter.
export const BENCH_SPEC = { name: "zsbench", dir: BENCH_DIR, map: "MAP01", settleTics: 175 };

// [rc4l] A log's benchmark times as gate readings named prefix + benchmark, and whether the mod logged its end.
export function benchReadings(log, prefix = "") {
  const rows = [...String(log).matchAll(/zsbench (\w+) (-?[\d.]+)/g)].map((m) => {
    const ms = Number(m[2]);
    return { name: prefix + m[1], unit: "ms", available: ms >= 0, p50: ms, p99: ms };
  });
  return { rows, done: /zsbench done\b/.test(String(log)) };
}

// [rc4l] What is wrong with one run's readings: a mod that never finished, or a benchmark whose own result check failed and printed a negative time.
export function benchFaults({ rows, done }) {
  return [...(done ? [] : ["the benchmarks never logged zsbench done"]), ...rows.filter((r) => !r.available).map((r) => `${r.name} computed a wrong result`)];
}

// [rc4l] The gate's verdict as lines: the comparison, or where the first baseline was saved.
export function gateLines(gate) {
  return gate.saved ? [`baseline saved to ${gate.saved}`] : telemetry.formatCompare(gate.rows);
}

const REPO_ROOT = fileURLToPath(new URL("../../../", import.meta.url));

// [rc4l] The headless test binary a build of tests/ into build-tests leaves, under a multi-config generator's Release or a single-config one.
export function headlessBenchExe(root = REPO_ROOT, exists = fs.existsSync) {
  const candidates = ["Release/zandrox_tests_zscript.exe", "zandrox_tests_zscript.exe", "zandrox_tests_zscript"];
  return candidates.map((p) => path.join(root, "build-tests", p)).find((p) => exists(p)) ?? null;
}

// [rc4l] One run of the benchmarks in the headless binary, which compiles bench.zs alone and prints what the mod would.
export function headlessRun(exe, run = spawnSync) {
  const out = run(exe, ["--gtest_filter=Bench.*"], { env: { ...process.env, ZS_BENCH: "1" }, encoding: "utf8", timeout: 600000 });
  const read = benchReadings(out.stdout ?? "");
  return { rows: read.rows, faults: [...(out.status === 0 ? [] : [`the headless benchmark exited ${out.status}`]), ...benchFaults(read)] };
}

// [rc4l] One run on UZDoom: its interpreter, then its JIT with --jit, each launched afresh.
function uzdoomRun(jits) {
  const rows = [], faults = [];
  for (const jit of jits) {
    const played = playModInUzdoom(BENCH_SPEC, { extra: ["+vm_jit", jit] });
    const read = benchReadings(played.log, jit ? "jit." : "");
    faults.push(...played.faults, ...benchFaults(read));
    rows.push(...read.rows);
  }
  return { rows, faults };
}

// [rc4l] The page a staged web build serves, with the bench served as if staged and run on its map.
export const BENCH_PAGE = { file: "zsbench.pk3", query: `file=zsbench.pk3&map=${BENCH_SPEC.map}` };

// [rc4l] The browser tools in tools/web, which a test replaces.
async function webTools() {
  const [{ serveLocally }, { smokeIn }, { initFor }] = await Promise.all([import("../../web/serve.mjs"), import("../../web/firefox.mjs"), import("../../web/probe.mjs")]);
  return { serveLocally, smokeIn, initFor };
}

// [rc4l] One run in a browser: the staged build in dir loads the bench, and its console is read until the mod logs its end or the time runs out.
export async function browserRun(browser, dir, { web, seconds = 240 } = {}) {
  const { serveLocally, smokeIn, initFor } = web ?? (await webTools());
  const { server, origin } = await serveLocally(dir);
  try {
    const { lines } = await smokeIn(browser)({ url: `${origin}/?${BENCH_PAGE.query}`, seconds, focus: true, until: "zsbench done", onLine: () => {},
      init: initFor({ wads: [{ name: BENCH_PAGE.file, bytes: pk3(trialFiles(BENCH_DIR)) }] }) });
    const read = benchReadings(lines.join("\n"));
    return { rows: read.rows, faults: benchFaults(read) };
  } finally {
    server.close();
  }
}

// [rc4l] Each benchmark's median over the runs, and every fault any run had; a run may be async.
export async function medianRuns(runs, runOnce) {
  const all = [], faults = [];
  for (let i = 0; i < runs; i++) {
    const one = await runOnce();
    all.push(one.rows);
    faults.push(...one.faults);
  }
  return { readings: telemetry.medianReadings(all), faults };
}

// [rc4l] Prints the readings, gates them against the named baseline when no run failed, and gives the verdict.
function gateAndReport(label, baseline, { readings, faults }, update) {
  for (const r of readings) console.log(`zsbench ${r.name} ${r.p50.toFixed(3)} ms`);
  const gate = faults.length ? null : telemetry.perfGate(baseline, readings, { update });
  if (gate) for (const l of gateLines(gate)) console.log(l);
  return verdict(label, gate && !gate.pass ? [...faults, "a benchmark regressed"] : faults, "the benchmarks ran");
}

const flag = (name) => process.argv.includes(name);
const argValue = (name) => (process.argv.includes(name) ? process.argv[process.argv.indexOf(name) + 1] : undefined);
const runsArg = () => Math.max(1, Number(argValue("--runs")) || 3);

if (isMain(import.meta.url) && (flag("--uzdoom") || flag("--headless") || flag("--browser"))) {
  let r;
  if (flag("--uzdoom")) {
    r = gateAndReport("zsbench uzdoom", "zsbench-uzdoom", await medianRuns(runsArg(), () => uzdoomRun(flag("--jit") ? [0, 1] : [0])), flag("--update"));
  } else if (flag("--browser")) {
    const browser = argValue("--browser") ?? "chrome";
    const dir = path.resolve(argValue("--dir") ?? path.join(REPO_ROOT, "dist-web"));
    r = fs.existsSync(path.join(dir, "index.html"))
      ? gateAndReport(`zsbench ${browser}`, `zsbench-${browser}`, await medianRuns(runsArg(), () => browserRun(browser, dir)), flag("--update"))
      : verdict(`zsbench ${browser}`, [`no staged web build in ${dir}: run web_compile.sh, or pass --dir`], "");
  } else {
    const exe = argValue("--exe") ?? headlessBenchExe();
    r = exe ? gateAndReport("zsbench headless", "zsbench-headless", await medianRuns(runsArg(), () => headlessRun(exe)), flag("--update"))
      : verdict("zsbench headless", ["no headless test binary: build tests/ into build-tests, or pass --exe"], "");
  }
  console.log(r.line);
  process.exit(r.failed);
} else {
  runScenarioIfMain(import.meta.url, () => ({
    name: "zsbench", wad: pk3(trialFiles(BENCH_DIR)), maps: [BENCH_SPEC.map], sides: [{ name: "vk" }],
    judgeLaunch: async (c, inst, label) => {
      await cap.waitTics(c, BENCH_SPEC.settleTics);
      const read = benchReadings(readLog(inst.log) + "\n" + readLog(inst.stdioLog));
      return gateAndReport(`zsbench ${label}`, "zsbench-fua", { readings: read.rows, faults: benchFaults(read) }, flag("--update"));
    },
  }), compareEachLaunch);
}
