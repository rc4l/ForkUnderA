// [rc4l] The ZScript interpreter's benchmarks (features/zscript/bench) on ours, or with --uzdoom on a UZDoom build, gated against a saved baseline.
//
// usage:  node scenarios/zscriptbench.mjs [--uzdoom [--jit]] [--runs N] [--update]
//
// The mod prints `zsbench <name> <ms>` per benchmark and `zsbench done`; each benchmark's reading is the median of the
// runs. UZDoom runs with its JIT off, the interpreter FUA's is measured against, and --jit adds its JIT's readings.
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

const flag = (name) => process.argv.includes(name);
const runsArg = () => Math.max(1, Number(process.argv[process.argv.indexOf("--runs") + 1]) || 3);

// [rc4l] Each run's readings on UZDoom, interpreter first and the JIT's after with --jit, and every fault any run logged.
function uzdoomRuns(runs, jits) {
  const all = [], faults = [];
  for (let i = 0; i < runs; i++) {
    const rows = [];
    for (const jit of jits) {
      const played = playModInUzdoom(BENCH_SPEC, { extra: ["+vm_jit", jit] });
      const read = benchReadings(played.log, jit ? "jit." : "");
      faults.push(...played.faults, ...benchFaults(read));
      rows.push(...read.rows);
    }
    all.push(rows);
  }
  return { readings: telemetry.medianReadings(all), faults };
}

if (isMain(import.meta.url) && flag("--uzdoom")) {
  const { readings, faults } = uzdoomRuns(runsArg(), flag("--jit") ? [0, 1] : [0]);
  for (const r of readings) console.log(`zsbench ${r.name} ${r.p50.toFixed(3)} ms`);
  const gate = faults.length ? null : telemetry.perfGate("zsbench-uzdoom", readings, { update: flag("--update") });
  if (gate) for (const l of gateLines(gate)) console.log(l);
  const r = verdict("zsbench uzdoom", gate && !gate.pass ? [...faults, "a benchmark regressed"] : faults, "the benchmarks ran");
  console.log(r.line);
  process.exit(r.failed);
} else {
  runScenarioIfMain(import.meta.url, () => ({
    name: "zsbench", wad: pk3(trialFiles(BENCH_DIR)), maps: [BENCH_SPEC.map], sides: [{ name: "vk" }],
    judgeLaunch: async (c, inst, label) => {
      await cap.waitTics(c, BENCH_SPEC.settleTics);
      const read = benchReadings(readLog(inst.log) + "\n" + readLog(inst.stdioLog));
      const faults = benchFaults(read);
      for (const row of read.rows) console.log(`zsbench ${row.name} ${row.p50.toFixed(3)} ms`);
      const gate = faults.length ? null : telemetry.perfGate("zsbench-fua", read.rows, { update: flag("--update") });
      if (gate) for (const l of gateLines(gate)) console.log(l);
      return verdict(`zsbench ${label}`, gate && !gate.pass ? [...faults, "a benchmark regressed"] : faults, "the benchmarks ran");
    },
  }), compareEachLaunch);
}
