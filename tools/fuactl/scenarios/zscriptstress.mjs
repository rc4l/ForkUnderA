// [rc4l] trial_stress timed: two thousand script movers, then their DECORATE twins, on ours by the thinkers' time a tic, and with --uzdoom on a UZDoom build by its profilethinkers report, its JIT off and on.
//
// usage:  node scenarios/zscriptstress.mjs [--engine PATH] [--update]   # ours, gated against this machine's baseline
//         node scenarios/zscriptstress.mjs --uzdoom                     # UZDoom's readings, printed beside nothing to gate
import fs from "node:fs";
import os from "node:os";
import path from "node:path";
import { UdmfMap, wad, mapLumps, pk3 } from "../src/udmf.mjs";
import { runScenarioIfMain, compareEachLaunch, MUTE, isMain } from "../src/template.mjs";
import { runUzdoom, uzdoomEntered } from "../src/uzdoom.mjs";
import * as cap from "../src/capture.mjs";
import * as telemetry from "../src/telemetry.mjs";
import { trialFiles, TRIALS_DIR, uzdoomScriptErrors, verdict } from "./zscripttrial.mjs";

export const STRESS_DIR = path.join(TRIALS_DIR, "trial_stress");
// [rc4l] The two runs: the script movers, and the same movers in DECORATE.
export const RUNNERS = [{ name: "script", summon: "StressRunner" }, { name: "decorate", summon: "StressRunnerPlain" }];
// [rc4l] Readings start once the movers are spread out and stop before the runner's last tic (StressRunner.LASTS).
const SETTLE_TICS = 140;
const READ_GAP_TICS = 70;
const READS = 5;
// [rc4l] Frames held to the tic rate, so the thinkers' per-frame median is one tic's.
export const STRESS_SIDE = { name: "vk", launchCvars: { ...MUTE, vid_maxfps: 35 } };

// [rc4l] An open room the movers have to themselves, the player at its south end facing north, where the runner is summoned.
export function buildStressMap() {
  const m = new UdmfMap();
  m.room(0, 0, 4096, 4096, { heightfloor: 0, heightceiling: 256, texturefloor: "FLOOR4_8", textureceiling: "CEIL3_5", lightlevel: 192 },
    () => ({ side: { texturemiddle: "STARTAN2" } }));
  m.thing({ x: 2048, y: 300, angle: 90, type: 1 });
  return wad(mapLumps("MAP01", m));
}

// [rc4l] The trial's files with the room as its MAP01.
export function buildStressPk3() {
  return pk3([...trialFiles(STRESS_DIR), { name: "maps/MAP01.wad", data: buildStressMap() }]);
}

// [rc4l] Each profilethinkers report in UZDoom's log as its classes' summed total, in ms.
export function profileTotals(log) {
  const totals = [];
  let sum = null;
  for (const line of String(log).split(/\r?\n/)) {
    if (/Total, ms\s+Averg, ms/.test(line)) { if (sum !== null) totals.push(sum); sum = 0; continue; }
    const m = /^\s*(\d+\.\d+)\s+\d+\.\d+\s+\d+\s+\S/.exec(line.replace(/\x1c./g, ""));
    if (sum !== null && m) sum += Number(m[1]);
  }
  if (sum !== null) totals.push(sum);
  return totals;
}

const median = (v) => [...v].sort((a, b) => a - b)[Math.floor(v.length / 2)];

// [rc4l] One UZDoom run of a runner with its JIT off or on: the median of its reports, or the faults that kept it from any.
export function uzdoomStressRun(runner, jit, { run = runUzdoom, dir = fs.mkdtempSync(path.join(os.tmpdir(), "zsstress-uz-")) } = {}) {
  const file = path.join(dir, "trial_stress.pk3");
  fs.writeFileSync(file, buildStressPk3());
  const reads = Array.from({ length: READS }, () => `profilethinkers 8;wait ${READ_GAP_TICS}`).join(";");
  const log = run({ pk3: file, map: "MAP01", chain: `wait 2;summon ${runner.summon};wait ${SETTLE_TICS};${reads};quit`, dir: path.join(dir, "run"), timeoutMs: 120000, extra: ["+vm_jit", jit] });
  const totals = profileTotals(log);
  const faults = [...(uzdoomEntered(log, "MAP01") ? [] : ["UZDoom never entered MAP01"]), ...uzdoomScriptErrors(log), ...(totals.length ? [] : ["no profilethinkers report"])];
  return { reading: totals.length ? median(totals) : NaN, faults };
}

// [rc4l] A reading as a gate row named for its run.
export const stressRow = (name, ms) => ({ name: `zsstress/${name}`, unit: "ms", available: Number.isFinite(ms), p50: ms, p99: ms });

// [rc4l] One run on ours: the runner summoned, then the thinkers' median time a tic over the reads.
export async function oursStressRun(c, runner) {
  await cap.exec(c, `summon ${runner.summon}`);
  await cap.waitTics(c, SETTLE_TICS, { timeoutMs: 60000 });
  const runs = [];
  for (let i = 0; i < READS; i++) {
    if (i > 0) await cap.waitTics(c, READ_GAP_TICS);
    runs.push(telemetry.parseConsoleJson(await cap.exec(c, "fua_stats json sim/", cap.SLOW_COMMAND)));
  }
  const row = telemetry.medianReadings(runs.map((rows) => rows.filter((r) => r.name === "sim/thinkers")))[0];
  return row?.available ? row.p50 : NaN;
}

const flag = (name) => process.argv.includes(name);

if (isMain(import.meta.url) && flag("--uzdoom")) {
  const faults = [];
  for (const runner of RUNNERS) for (const jit of [0, 1]) {
    const r = uzdoomStressRun(runner, jit);
    faults.push(...r.faults);
    console.log(`zsstress uzdoom ${runner.name} jit ${jit}: ${r.reading.toFixed(3)} ms a tic`);
  }
  const v = verdict("zsstress uzdoom", faults, "every run reported its thinkers");
  console.log(v.line);
  process.exit(v.failed);
} else {
  // [rc4l] Each runner in a launch of its own, so the script run's movers never share a level with the DECORATE ones.
  let run = 0;
  const readings = [];
  runScenarioIfMain(import.meta.url, () => ({
    name: "zsstress", wad: buildStressPk3(), maps: ["MAP01"], sides: RUNNERS.map((r) => ({ ...STRESS_SIDE, name: r.name })),
    judgeLaunch: async (c, inst, label) => {
      const runner = RUNNERS[run++];
      const ms = await oursStressRun(c, runner);
      readings.push(stressRow(runner.name, ms));
      console.log(`zsstress ${runner.name}: ${ms.toFixed(3)} ms a tic`);
      if (readings.length < RUNNERS.length) return verdict(`zsstress ${label}`, Number.isFinite(ms) ? [] : ["no thinker reading"], `${ms.toFixed(3)} ms a tic`);
      const missing = readings.filter((r) => !r.available).map((r) => r.name);
      const gate = missing.length ? null : telemetry.perfGate("zsstress", readings, { update: flag("--update") });
      if (gate && !gate.saved) for (const l of telemetry.formatCompare(gate.rows)) console.log(l);
      return verdict(`zsstress ${label}`, [...missing.map((n) => `no reading for ${n}`), ...(gate && !gate.pass ? ["slower than the baseline"] : [])], gate?.saved ? `baseline saved to ${gate.saved}` : "within the baseline");
    },
  }), compareEachLaunch);
}
