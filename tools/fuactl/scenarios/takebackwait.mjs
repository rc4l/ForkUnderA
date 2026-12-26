// [Doruk-Aksoy] Tics made to finish just after a frame's top: exit 0 when the frame waits for them and the game keeps its tics, where drawing another frame first ran a 20 ms playsim at 25 tics a second beside 50 fps.
//
// usage:  node scenarios/takebackwait.mjs [port]
import { runScenarioIfMain, compareEachLaunch } from "../src/template.mjs";
import * as cap from "../src/capture.mjs";
import { parseConsoleJson } from "../src/telemetry.mjs";
import { buildTicOverloadWad, statOf } from "./ticoverload.mjs";

// [Doruk-Aksoy] In turn: each step's playsim, its fills, the frame cap, and the tics a second it must keep, between a build that waits (35 and 28) and one that draws first (25 and 22.5).
export const STEPS = [
  { name: "a tic that fits its slot", playsimUs: 20000, fillUs: 0, fps: 50, least: 31 },
  { name: "a tic over its slot", playsimUs: 32000, fillUs: 2000, fps: 90, least: 25.5 },
];
// [Doruk-Aksoy] The least of a step's frame cap its frames must reach, since the wait may not trade frames for tics.
export const FRAMES_KEPT = 0.8;
const SETTLE_MS = 3000, SECONDS = 5;

// [Doruk-Aksoy] One step's verdict on its tics and its frames.
export function judgeStep(label, step, { took, ticsPerSecond, fps }) {
  if (!took) return { line: `FAIL ${label}: fua_debug_playsim_us did not take, so this binary cannot slow its tics`, failed: 1 };
  const read = `${step.name}: ${Number(ticsPerSecond).toFixed(1)} tics/s with ${step.playsimUs / 1000} ms tics and ${step.fillUs / 1000} ms fills at ${Number(fps).toFixed(0)} of ${step.fps} fps`;
  const faults = [];
  if (!(ticsPerSecond >= step.least)) faults.push(`under ${step.least} tics a second, finished tics waiting out a frame`);
  if (!(fps >= step.fps * FRAMES_KEPT)) faults.push("frames lost to the wait");
  return faults.length ? { line: `FAIL ${label}: ${faults.join("; ")} (${read})`, failed: 1 } : { line: `PASS ${label}: ${read}`, failed: 0 };
}

export async function judgeLaunch(c, inst, label) {
  const lines = [];
  let failed = 0;
  for (const step of STEPS) {
    await cap.exec(c, `vid_maxfps ${step.fps}`);
    await cap.exec(c, `fua_debug_fill_us ${step.fillUs}`);
    await cap.exec(c, `fua_debug_playsim_us ${step.playsimUs}`);
    const took = cap.echoedCvar(await cap.exec(c, "fua_debug_playsim_us"), "fua_debug_playsim_us") === String(step.playsimUs);
    await cap.sleep(SETTLE_MS);
    const tic = cap.ticOf(await c.rpc("sim.tic")), began = performance.now();
    await cap.sleep(SECONDS * 1000);
    const ticsPerSecond = (cap.ticOf(await c.rpc("sim.tic")) - tic) / ((performance.now() - began) / 1000);
    const fps = 1000 / statOf(parseConsoleJson(await cap.exec(c, "fua_stats json frame/ms", cap.SLOW_COMMAND)), "frame/ms", "mean");
    const verdict = judgeStep(label, step, { took, ticsPerSecond, fps });
    lines.push(verdict.line);
    failed += verdict.failed;
  }
  for (const reset of ["fua_debug_playsim_us 0", "fua_debug_fill_us 0", "vid_maxfps 0"]) await cap.exec(c, reset);
  return { line: lines.join("\n"), failed };
}

runScenarioIfMain(import.meta.url, () => ({ name: "takebackwait", wad: buildTicOverloadWad(), maps: ["MAP01"], sides: [{ name: "vk", cvars: { fua_gamethread: 1 } }], judgeLaunch }), compareEachLaunch);
