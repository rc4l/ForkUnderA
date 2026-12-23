// [Doruk-Aksoy] A threaded client's render copy fills made to cost what DnD's mirror pass does, then a hitch: exit 0 when no frame pays two fills, as every other one did running an owed tic inline, when tics too dear to run inline leave no tic owed for good, and when tics too slow to catch up hold their catch-up.
//
// usage:  node scenarios/takebackfill.mjs [port]
import { runScenarioIfMain, compareNetplay } from "../src/template.mjs";
import { SNAP_SERVER_CVARS } from "../src/netplay.mjs";
import * as cap from "../src/capture.mjs";
import { parseConsoleJson } from "../src/telemetry.mjs";
import { buildTicOverloadWad, statOf } from "./ticoverload.mjs";

// [Doruk-Aksoy] A DnD client's fill with its mirror pass, about 13 ms a tic in the snapshot team's perf rows.
export const FILL_US = 13000;
// [Doruk-Aksoy] And its tic's playsim, cheap enough to run inline (kInlineCatchUpMs), so a frame running one with two fills takes longer than a tic.
export const PLAYSIM_US = 4000;
// [Doruk-Aksoy] A tic too dear to run inline beside a light fill, which after a hitch kept a tic owed at every take-back with time to spare.
export const DEAR_PLAYSIM_US = 9000, LIGHT_FILL_US = 2000;
// [Doruk-Aksoy] The most tics due a threaded start may average once the hitch is past; a tic owed for good read 2.
export const DUE_CEILING = 1.3;
// [Doruk-Aksoy] A tic nearly a slot long, as a Complex Doom client's game thread ran (26 ms), and a fill that makes the pair overrun the slot, so a tic stays owed whatever the catch-up does.
export const SLOW_PLAYSIM_US = 26000, SLOW_FILL_US = 5000;
const SECONDS = 5;
// [Doruk-Aksoy] The hitch that puts a frame a tic behind: fills this slow for this long.
const KICK_US = 60000, KICK_MS = 150;

// [Doruk-Aksoy] The frame p95 allowed, about one frame in sixteen paying two fills and a tic (31 ms) where one fill and an inline tic fit; p99 caught other engines' load on the machine.
export const FRAME_CEILING_MS = 24;

// [Doruk-Aksoy] The tics run on the game thread so far, from fua_gamethread_report, NaN when the binary has none.
export function threadedOf(text) {
  const m = /game thread: (\d+) tics on its own thread/.exec(text ?? "");
  return m ? Number(m[1]) : NaN;
}

// [Doruk-Aksoy] The verdict: the stall took, the game kept its tic rate and no frame paid two fills, the share of tics inline (half when they did) read beside.
export function judgeTakeBackFill(label, { took, tics, threaded, seconds, frameP95 }) {
  if (!took) return { line: `FAIL ${label}: fua_debug_fill_us did not take, so this binary cannot slow its fills`, failed: 1 };
  if (!(tics > 0) || !Number.isFinite(threaded)) return { line: `FAIL ${label}: no tics counted (${tics} tics, ${threaded} threaded)`, failed: 1 };
  const inline = Math.max(0, tics - threaded) / tics;
  const perSecond = tics / seconds;
  const faults = [];
  if (!(perSecond > 30)) faults.push(`${perSecond.toFixed(1)} tics a second`);
  if (!(frameP95 < FRAME_CEILING_MS)) faults.push(`frames p95 ${Number(frameP95).toFixed(1)} ms`);
  const read = `${tics - threaded} of ${tics} tics inline (${(inline * 100).toFixed(0)}%), ${perSecond.toFixed(1)} tics/s, frames p95 ${Number(frameP95).toFixed(1)} ms`;
  return faults.length ? { line: `FAIL ${label}: ${faults.join("; ")} (${read})`, failed: 1 } : { line: `PASS ${label}: ${read}`, failed: 0 };
}

// [Doruk-Aksoy] The tics due a threaded start averaged over fua_stats's frames, NaN when the binary counts none.
export function duePerStart(rows) {
  const of = (name) => rows.find((r) => r.name === name);
  const due = of("handoff/backlog_tics"), started = of("handoff/threaded_tics");
  return due && started && started.mean > 0 ? due.mean / started.mean : NaN;
}

// [Doruk-Aksoy] The verdict on a dear tic's backlog: drained after the hitch, not a tic owed at every take-back.
export function judgeOwed(label, { duePer }) {
  if (!Number.isFinite(duePer)) return { line: `FAIL ${label}: no threaded tics counted`, failed: 1 };
  const read = `${duePer.toFixed(2)} tics due a threaded start with ${DEAR_PLAYSIM_US / 1000} ms tics`;
  return duePer < DUE_CEILING ? { line: `PASS ${label}: ${read}`, failed: 0 } : { line: `FAIL ${label}: a tic owed for good after the hitch, ${read}`, failed: 1 };
}

// [Doruk-Aksoy] One run with fills of fillUs and tics of playsimUs: a hitch, a second to settle, then the tics, the threaded ones and the handoff's and frames' counters over a few more.
async function hitchRun(c, fillUs, playsimUs) {
  await cap.exec(c, `fua_debug_fill_us ${fillUs}`);
  await cap.exec(c, `fua_debug_playsim_us ${playsimUs}`);
  const took = cap.echoedCvar(await cap.exec(c, "fua_debug_fill_us"), "fua_debug_fill_us") === String(fillUs);
  await cap.sleep(500);
  await cap.exec(c, `fua_debug_fill_us ${KICK_US}`);
  await cap.sleep(KICK_MS);
  await cap.exec(c, `fua_debug_fill_us ${fillUs}`);
  await cap.sleep(1000);
  const tic0 = cap.ticOf(await c.rpc("sim.tic"));
  const threaded0 = threadedOf(await cap.exec(c, "fua_gamethread_report"));
  const began = Date.now();
  await cap.sleep(SECONDS * 1000);
  const tics = cap.ticOf(await c.rpc("sim.tic")) - tic0;
  const threaded = threadedOf(await cap.exec(c, "fua_gamethread_report")) - threaded0;
  const seconds = (Date.now() - began) / 1000;
  const rows = [...parseConsoleJson(await cap.exec(c, "fua_stats json handoff/", cap.SLOW_COMMAND)), ...parseConsoleJson(await cap.exec(c, "fua_stats json frame/ms", cap.SLOW_COMMAND))];
  await cap.exec(c, "fua_debug_fill_us 0");
  await cap.exec(c, "fua_debug_playsim_us 0");
  return { took, tics, threaded, seconds, duePer: duePerStart(rows), frameP95: statOf(rows, "frame/ms", "p95"), held: statOf(rows, "handoff/owed_held", "mean") };
}

// [Doruk-Aksoy] The verdict on tics that cannot catch up: a catch-up that gains nothing is held, as Complex Doom's took back nearly every frame and fell from 68-79 fps to 52.
export function judgeSlowTics(label, { held, duePer }) {
  const read = `${Number(held).toFixed(2)} owed tics held a frame, ${Number(duePer).toFixed(2)} tics due a threaded start with ${SLOW_PLAYSIM_US / 1000} ms tics and ${SLOW_FILL_US / 1000} ms fills`;
  return held > 0 ? { line: `PASS ${label}: ${read}`, failed: 0 } : { line: `FAIL ${label}: a catch-up that gains nothing never held, ${read}`, failed: 1 };
}

export async function judgeNetplay(set, label) {
  const c = set.clients[0].c;
  const cheap = judgeTakeBackFill(label, await hitchRun(c, FILL_US, PLAYSIM_US));
  const dear = judgeOwed(label, await hitchRun(c, LIGHT_FILL_US, DEAR_PLAYSIM_US));
  const slow = judgeSlowTics(label, await hitchRun(c, SLOW_FILL_US, SLOW_PLAYSIM_US));
  return { lines: [cheap.line, dear.line, slow.line], failed: cheap.failed + dear.failed + slow.failed };
}

// [Doruk-Aksoy] One client on loopback at snapshot level 3, its tics on the game thread.
export const CONFIGS = [{ name: "threaded", players: 1, serverCvars: { ...SNAP_SERVER_CVARS, fua_snap_nolegacy: 3 }, clientCvars: { fua_client_gamethread: 1 } }];

runScenarioIfMain(import.meta.url, () => ({ name: "takebackfill", wad: buildTicOverloadWad(), maps: ["MAP01"], configs: CONFIGS, judgeNetplay }), compareNetplay);
