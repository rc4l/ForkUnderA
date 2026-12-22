// [Doruk-Aksoy] A long level precache keeps the window answering Windows: exit 0 when, with each material's making slowed (a slow machine's Guncaster on a small map), Windows marks the window Not Responding without the precache's message peeks and never with them.
//
// usage:  node scenarios/precacheresponsive.mjs [port], or fuactl scenarios precacheresponsive [--opengl]
// The precache ran on the main thread without reading a message for seconds, so a tester's first Guncaster launch showed Not Responding and was closed.
import fs from "node:fs";
import { runScenarioIfMain, FREEDOOM2 } from "../src/template.mjs";
import { apiArgs } from "../src/play.mjs";

// [Doruk-Aksoy] Milliseconds each precached material waits, and the precache length below which Windows' five seconds were never reached.
export const STALL_MS = 40;
export const MIN_PRECACHE_MS = 9000;
export const PRECACHE_SIDES = [{ name: "unpeeked", launchCvars: { fua_dg_precache_responsive: "0" }, expectHung: true }, { name: "peeked", expectHung: false }];

// [Doruk-Aksoy] The precache's length and longest stretch without a peek from the engine's report, or null where it has not printed them.
export function parsePrecacheReport(text) {
  const made = /marked textures \([\d.]+ MB\) made ahead in (\d+) ms/.exec(String(text));
  const gap = /longest stretch without a message peek (\d+) ms/.exec(String(text));
  return made && gap ? { ms: Number(made[1]), longestMs: Number(gap[1]) } : null;
}

// [Doruk-Aksoy] One side's verdict: its precache long enough to test, and Windows' hung flag seen as the side expects.
export function judgePrecacheResponsive(side, { report, hungPolls, polls }) {
  if (!report) return { line: `FAIL ${side.name}: no precache report in the log`, failed: 1 };
  if (report.ms < MIN_PRECACHE_MS) return { line: `FAIL ${side.name}: the precache took ${report.ms} ms, under the ${MIN_PRECACHE_MS} ms it needs to reach Windows' timeout`, failed: 1 };
  if (polls === 0) return { line: `FAIL ${side.name}: the window was never seen during the precache`, failed: 1 };
  const hung = hungPolls > 0, what = `${hungPolls} of ${polls} looks Not Responding over a ${report.ms} ms precache, longest stretch without a peek ${report.longestMs} ms`;
  return hung === side.expectHung ? { line: `PASS ${side.name}: ${what}`, failed: 0 } : { line: `FAIL ${side.name}: ${what}`, failed: 1 };
}

async function runSide({ port, side, api }) {
  const { launchInstance, stopInstance, enginePid } = await import("../src/launch.mjs");
  const { engineWindows } = await import("../src/window.mjs");
  const { sleep } = await import("../src/capture.mjs");
  const cvars = { snd_sfxvolume: 0, snd_musicvolume: 0, cl_fua_caching: 2, fua_dg_verbose: 1, fua_debug_precache_stall_ms: STALL_MS, ...(side.launchCvars || {}) };
  const inst = await launchInstance({ port, engine: process.env.FUACTL_ENGINE, map: "MAP01", iwad: FREEDOOM2, focus: false, cvars, extraArgs: apiArgs(api) });
  let polls = 0, hungPolls = 0, report = null;
  try {
    const deadline = Date.now() + 120000;
    // [Doruk-Aksoy] Windows' own view of the engine's windows until the precache reports, since the bridge cannot answer while it runs.
    while (!report && Date.now() < deadline) {
      const pid = enginePid(inst);
      const mine = engineWindows().windows.filter((w) => w.pid === pid);
      report = parsePrecacheReport(fs.existsSync(inst.log) ? fs.readFileSync(inst.log, "utf8") : "");
      if (mine.length && !report) { polls++; if (mine.some((w) => w.hung)) hungPolls++; }
      if (!report) await sleep(250);
    }
  } finally {
    await stopInstance(inst);
  }
  return judgePrecacheResponsive(side, { report, hungPolls, polls });
}

// [Doruk-Aksoy] Both sides on the API the runner's first side names, as it hands another API only one side of a scenario with no boxes.
export async function comparePrecacheResponsive({ port = 7874, sides = PRECACHE_SIDES } = {}) {
  if (process.platform !== "win32") return { lines: ["skipped: it reads Windows' Not Responding flag"], failed: 0, skipped: true };
  const api = ((sides || [])[0] || {}).api;
  const lines = [];
  let failed = 0;
  for (const side of PRECACHE_SIDES) {
    const r = await runSide({ port, side, api });
    lines.push(r.line);
    failed += r.failed;
  }
  return { lines, failed };
}

runScenarioIfMain(import.meta.url, () => ({ name: "precacheresponsive", sides: PRECACHE_SIDES }), comparePrecacheResponsive);
