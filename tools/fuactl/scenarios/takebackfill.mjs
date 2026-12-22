// [Doruk-Aksoy] A threaded client's every render copy fill made to cost what DnD's mirror pass does: exit 0 when its tics stay on the game thread, rather than every other one running inline with a second fill in its frame.
//
// usage:  node scenarios/takebackfill.mjs [port]
import { runScenarioIfMain, compareNetplay } from "../src/template.mjs";
import { SNAP_SERVER_CVARS } from "../src/netplay.mjs";
import * as cap from "../src/capture.mjs";
import { buildTicOverloadWad } from "./ticoverload.mjs";

// [Doruk-Aksoy] A DnD client's fill with its mirror pass, about 13 ms a tic in the snapshot team's perf rows.
export const FILL_US = 13000;
// [Doruk-Aksoy] And its tic's playsim, cheap enough to run inline (kInlineCatchUpMs), so a frame running one with two fills takes longer than a tic.
export const PLAYSIM_US = 4000;
const SECONDS = 5;
// [Doruk-Aksoy] The hitch that puts a frame a tic behind: fills this slow for this long.
const KICK_US = 60000, KICK_MS = 150;

// [Doruk-Aksoy] The share of tics that may still run inline; a build filling at each take-back ran half.
export const INLINE_CEILING = 0.05;

// [Doruk-Aksoy] The tics run on the game thread so far, from fua_gamethread_report, NaN when the binary has none.
export function threadedOf(text) {
  const m = /game thread: (\d+) tics on its own thread/.exec(text ?? "");
  return m ? Number(m[1]) : NaN;
}

// [Doruk-Aksoy] The verdict: the stall took, the game kept its tic rate, and nearly every tic ran on the game thread.
export function judgeTakeBackFill(label, { took, tics, threaded, seconds }) {
  if (!took) return { line: `FAIL ${label}: fua_debug_fill_us did not take, so this binary cannot slow its fills`, failed: 1 };
  if (!(tics > 0) || !Number.isFinite(threaded)) return { line: `FAIL ${label}: no tics counted (${tics} tics, ${threaded} threaded)`, failed: 1 };
  const inline = Math.max(0, tics - threaded) / tics;
  const perSecond = tics / seconds;
  const faults = [];
  if (!(inline < INLINE_CEILING)) faults.push(`${(inline * 100).toFixed(0)}% of tics inline`);
  if (!(perSecond > 30)) faults.push(`${perSecond.toFixed(1)} tics a second`);
  const read = `${tics - threaded} of ${tics} tics inline, ${perSecond.toFixed(1)} tics/s`;
  return faults.length ? { line: `FAIL ${label}: ${faults.join("; ")} (${read})`, failed: 1 } : { line: `PASS ${label}: ${read}`, failed: 0 };
}

export async function judgeNetplay(set, label) {
  const c = set.clients[0].c;
  await cap.exec(c, `fua_debug_fill_us ${FILL_US}`);
  await cap.exec(c, `fua_debug_playsim_us ${PLAYSIM_US}`);
  const took = cap.echoedCvar(await cap.exec(c, "fua_debug_fill_us"), "fua_debug_fill_us") === String(FILL_US);
  // [Doruk-Aksoy] A hitch as a DnD client meets, then a second to settle and the tics counted over a few more.
  await cap.sleep(500);
  await cap.exec(c, `fua_debug_fill_us ${KICK_US}`);
  await cap.sleep(KICK_MS);
  await cap.exec(c, `fua_debug_fill_us ${FILL_US}`);
  await cap.sleep(1000);
  const tic0 = cap.ticOf(await c.rpc("sim.tic"));
  const threaded0 = threadedOf(await cap.exec(c, "fua_gamethread_report"));
  const began = Date.now();
  await cap.sleep(SECONDS * 1000);
  const tics = cap.ticOf(await c.rpc("sim.tic")) - tic0;
  const threaded = threadedOf(await cap.exec(c, "fua_gamethread_report")) - threaded0;
  const seconds = (Date.now() - began) / 1000;
  await cap.exec(c, "fua_debug_fill_us 0");
  await cap.exec(c, "fua_debug_playsim_us 0");
  return judgeTakeBackFill(label, { took, tics, threaded, seconds });
}

// [Doruk-Aksoy] One client on loopback at snapshot level 3, its tics on the game thread.
export const CONFIGS = [{ name: "threaded", players: 1, serverCvars: { ...SNAP_SERVER_CVARS, fua_snap_nolegacy: 3 }, clientCvars: { fua_client_gamethread: 1 } }];

runScenarioIfMain(import.meta.url, () => ({ name: "takebackfill", wad: buildTicOverloadWad(), maps: ["MAP01"], configs: CONFIGS, judgeNetplay }), compareNetplay);
