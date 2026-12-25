// [Doruk-Aksoy] Tics made to cost what fights do: exit 0 when a playsim over its budget that one worker shortens keeps the frame's pools to one while the tic has no room for the rest and no longer, when one it does not shorten is tried once and given them back, and when neither a hitch nor the switch off tries.
//
// usage:  node scenarios/oneworker.mjs [port]
import { runScenarioIfMain, compareEachLaunch } from "../src/template.mjs";
import * as cap from "../src/capture.mjs";
import { buildTicOverloadWad } from "./ticoverload.mjs";

// [Doruk-Aksoy] In turn: each step's playsim, what more it takes beside all the workers, how long it runs, whether frames hitch as it starts, the switch, whether its last tics run beside one worker, and the trials it takes.
export const STEPS = [
  { name: "a hitch with time to spare", playsimUs: 20000, seconds: 5, hitch: true, on: 1, one: false, trials: 0 },
  { name: "over its budget unless beside one worker", playsimUs: 25000, workersUs: 8000, seconds: 10, on: 1, one: true, trials: 1 },
  { name: "caught up with no room for the rest", playsimUs: 22000, seconds: 5, on: 1, one: true, trials: 0 },
  { name: "room for the rest", playsimUs: 12000, seconds: 5, on: 1, one: false, trials: 0 },
  { name: "over its budget beside any workers", playsimUs: 32000, seconds: 10, on: 1, one: false, trials: 1 },
  { name: "over its budget with the switch off", playsimUs: 25000, workersUs: 8000, seconds: 5, on: 0, one: false, trials: 0 },
];
// [Doruk-Aksoy] The hitch: render copy fills this slow for this long.
const HITCH_US = 60000, HITCH_MS = 300;

// [Doruk-Aksoy] The threaded tics, those beside one worker, the times that switched on and the trials, from fua_gamethread_report, or null when the binary counts none.
export function parseReport(text) {
  const m = /game thread: (\d+) tics .*?, (\d+) tics beside one worker in (\d+) spells after (\d+) trials/.exec(String(text));
  return m ? { threaded: Number(m[1]), one: Number(m[2]), spells: Number(m[3]), trials: Number(m[4]) } : null;
}

// [Doruk-Aksoy] One step's verdict on its last second's tics, all beside one worker or none, and on its trials since it began.
export function judgeStep(label, step, began, before, after) {
  if (!began || !before || !after) return { line: `FAIL ${label}: fua_gamethread_report counts no tics beside one worker`, failed: 1 };
  const tics = after.threaded - before.threaded, one = after.one - before.one, trials = after.trials - began.trials;
  const read = `${step.name}: ${one} of ${tics} tics beside one worker with ${step.playsimUs / 1000} ms tics${step.workersUs ? ` and ${step.workersUs / 1000} more beside all` : ""}, ${trials} trials`;
  const ok = tics > 0 && one === (step.one ? tics : 0) && trials === step.trials;
  return { line: `${ok ? "PASS" : "FAIL"} ${label}: ${read}`, failed: ok ? 0 : 1 };
}

export async function judgeLaunch(c, inst, label) {
  const report = async () => parseReport(await cap.exec(c, "fua_gamethread_report", { maxMs: 6000 }));
  const lines = [];
  let failed = 0;
  for (const step of STEPS) {
    await cap.exec(c, `fua_gamethread_oneworker ${step.on}`);
    const began = await report();
    await cap.exec(c, `fua_debug_playsim_us ${step.playsimUs}`);
    await cap.exec(c, `fua_debug_playsim_workers_us ${step.workersUs ?? 0}`);
    if (step.hitch) {
      await cap.exec(c, `fua_debug_fill_us ${HITCH_US}`);
      await cap.sleep(HITCH_MS);
      await cap.exec(c, "fua_debug_fill_us 0");
    }
    await cap.sleep(step.seconds * 1000);
    const before = await report();
    await cap.sleep(1000);
    const verdict = judgeStep(label, step, began, before, await report());
    lines.push(verdict.line);
    failed += verdict.failed;
  }
  await cap.exec(c, "fua_debug_playsim_us 0");
  await cap.exec(c, "fua_debug_playsim_workers_us 0");
  await cap.exec(c, "fua_gamethread_oneworker 1");
  return { line: lines.join("\n"), failed };
}

runScenarioIfMain(import.meta.url, () => ({ name: "oneworker", wad: buildTicOverloadWad(), maps: ["MAP01"], sides: [{ name: "vk", cvars: { fua_gamethread: 1 } }], judgeLaunch }), compareEachLaunch);
