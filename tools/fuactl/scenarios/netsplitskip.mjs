// [Kaori-Chani] A server holding each tic's chunk datagrams 0 to 10 ms behind the reliable packet a
// script fills every tic, its client alternating fua_csnap_noskip: exit 0 when the passes with
// nothing new run with it on, are skipped with it off, and ghostMS a tic is lower when skipped.
//
// usage:  node scenarios/netsplitskip.mjs
import { UdmfMap, wad, mapLumps } from "../src/udmf.mjs";
import { acsScripts, hudMessage, gotoWord, PCD } from "../src/acs.mjs";
import { runScenarioIfMain, compareNetplay } from "../src/template.mjs";
import { SNAP_SERVER_CVARS, readEngineLog } from "../src/netplay.mjs";
import { THING } from "../src/doomnums.mjs";
import * as cap from "../src/capture.mjs";
import { who, result } from "../src/netacs.mjs";

// [Kaori-Chani] fua_snap_debug_chunkdelay's draw, and each phase's report windows, the newest of
// which, begun after the switch, is read.
export const CHUNK_DELAY_MS = 10, STATS_S = 2, WINDOWS = 3;
// [Kaori-Chani] The client's fua_csnap_noskip in each phase, alternating so drift falls on both.
export const PHASES = [1, 0, 1, 0];

// [Kaori-Chani] A HudMessage every tic from an OPEN script, sent reliably to every client in the
// tic's flush ahead of the pump: a legacy command naming no actor, which never bumps the stamp.
export function buildSplitWad() {
  const m = new UdmfMap();
  m.room(0, 0, 1024, 768, { heightfloor: 0, heightceiling: 256, texturefloor: "FLOOR4_8",
    textureceiling: "CEIL3_5", lightlevel: 192 }, () => ({ side: { texturemiddle: "STARTAN2" } }));
  for (const [type, x] of [[1, 128], [2, 256]]) m.thing({ x, y: 128, angle: 90, type });
  // [Kaori-Chani] 96 deaf ones facing the far wall, standing mirrors enough for ghostMS to measure.
  for (let i = 0; i < 12; i++) {
    for (let j = 0; j < 6; j++) {
      m.thing({ x: 96 + 72 * i, y: 320 + 72 * j, angle: 90, type: THING.Zombieman, ambush: true });
    }
  }
  const code = [...hudMessage(0, { id: 1, hold: 1 }), PCD.DELAYDIRECT, 1, ...gotoWord(0)];
  return wad(mapLumps("MAP01", m, { behavior: acsScripts([{ code, number: 1 }], ["split"]) }));
}

// [Kaori-Chani] The newest ghostframe line's ghostMS a fill, tics a fill, full runs a tic, passes
// with nothing new, those skipped, and full runs; null with no line carrying the counts.
export function readPasses(text) {
  const re = new RegExp(String.raw`\[snap\] ghostframe: [^\n]*?ghostMS [\d.]+ \(([\d.]+)/f\) \| `
    + String.raw`sim [^|\n]*\| tics ([\d.]+)/f runs ([\d.]+)/tic \((\d+) nothing new, `
    + String.raw`(\d+) skipped\)[^\n]*?\| (\d+) fills/5s`, "g");
  const all = [...text.matchAll(re)];
  if (!all.length) return null;
  const [, msPerFill, ticsPerFill, runs, nothingNew, skipped, fills] =
    all[all.length - 1].map(Number);
  const msPerTic = ticsPerFill > 0 ? msPerFill / ticsPerFill : 0;
  return { msPerTic, runs, nothingNew, skipped, fills };
}

// [Kaori-Chani] The newest refresh line's chunk delay and the pumps it held, null with no line.
export function readHeld(text) {
  const all = [...text.matchAll(/chunkdelay (\d+) ms \((\d+) held, (\d+) at the next pump\)/g)];
  if (!all.length) return null;
  const m = all[all.length - 1];
  return { delay: Number(m[1]), held: Number(m[2]), late: Number(m[3]) };
}

const mean = (xs) => xs.reduce((n, x) => n + x, 0) / xs.length;

// [Kaori-Chani] The verdict over the phases, each { noskip, passes, held }: the server split the
// tics, nothing-new passes ran with the skip off and were all skipped with it on, and ghostMS a
// tic fell.
export function judgeSplit(label, phases) {
  const faults = [];
  for (const [k, p] of phases.entries()) {
    const name = `phase ${k + 1} (fua_csnap_noskip ${p.noskip})`;
    if (!p.held || p.held.held === 0) faults.push(`${name}: the server held no chunks`);
    if (!p.passes) {
      faults.push(`${name}: no ghostframe line with the nothing-new counts`);
      continue;
    }
    const { nothingNew, skipped } = p.passes;
    if (nothingNew === 0) {
      faults.push(`${name}: no pass with nothing new, so no reliable packet reached the client `
        + "apart from its chunks");
    } else if (p.noskip && skipped !== 0) {
      faults.push(`${name}: ${skipped} of ${nothingNew} passes with nothing new skipped`);
    } else if (!p.noskip && skipped !== nothingNew) {
      faults.push(`${name}: ${skipped} of ${nothingNew} passes with nothing new skipped, not all`);
    }
  }
  const read = (noskip) => phases.filter((p) => p.noskip === noskip && p.passes)
    .map((p) => p.passes);
  const off = read(1), on = read(0);
  let summary = "no phases read";
  if (off.length && on.length) {
    const offMs = mean(off.map((p) => p.msPerTic)), onMs = mean(on.map((p) => p.msPerTic));
    const share = mean(off.map((p) => (p.fills > 0 ? p.nothingNew / p.fills : 0)));
    if (!(onMs < offMs)) {
      faults.push(`ghostMS a tic was ${onMs.toFixed(3)} skipping, not below ${offMs.toFixed(3)} `
        + "running them");
    }
    summary = `ghostMS a tic ${offMs.toFixed(3)} running the passes with nothing new (`
      + `${(100 * share).toFixed(0)}% of the runs) and ${onMs.toFixed(3)} skipping them`;
  }
  return result(label, faults, summary);
}

export async function judgeNetplay(set, label) {
  const sc = set.server.c;
  const [client] = set.clients;
  await cap.exec(sc, `fua_snap_debug_chunkdelay ${CHUNK_DELAY_MS}`, { quietMs: 100 });
  await cap.exec(sc, `fua_snap_stats ${STATS_S}`, { quietMs: 100 });
  await cap.exec(client.c, `fua_snap_stats ${STATS_S}`, { quietMs: 100 });
  const phases = [];
  for (const noskip of PHASES) {
    await cap.exec(client.c, `fua_csnap_noskip ${noskip}`, { quietMs: 100 });
    const serverFrom = readEngineLog(set.server.inst).length;
    const clientFrom = readEngineLog(client.inst).length;
    await cap.sleep(STATS_S * 1000 * WINDOWS);
    phases.push({ noskip, passes: readPasses(readEngineLog(client.inst).slice(clientFrom)),
      held: readHeld(readEngineLog(set.server.inst).slice(serverFrom)) });
  }
  await cap.exec(client.c, "fua_csnap_noskip 0", { quietMs: 100 });
  await cap.exec(sc, "fua_snap_debug_chunkdelay 0", { quietMs: 100 });
  await cap.exec(sc, "fua_snap_stats 0", { quietMs: 100 });
  await cap.exec(client.c, "fua_snap_stats 0", { quietMs: 100 });
  return judgeSplit(`${label} ${who(client)}`, phases);
}

// [Kaori-Chani] Level 3 and one player, its frames uncapped so a packet's fill lands apart from its
// tic's.
// [Doruk-Aksoy] Inline, as a threaded client parses only at a take-back and so has no such fill.
export const CONFIGS = [{ name: "snap3", players: 1,
  clientCvars: { cl_capfps: 0, fua_client_gamethread: 0 },
  serverCvars: { ...SNAP_SERVER_CVARS, fua_snap_nolegacy: 3 } }];

runScenarioIfMain(import.meta.url, () => ({ name: "netsplitskip", wad: buildSplitWad(),
  maps: ["MAP01"], configs: CONFIGS, judgeNetplay }), compareNetplay);
