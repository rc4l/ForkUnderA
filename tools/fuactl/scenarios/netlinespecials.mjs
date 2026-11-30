// [Doruk-Aksoy] Action specials 256 to 270 in a netgame (features/line-specials): the server's script 1 kills the barrels whose death runs each
// special; exit 0 when the server's sectors stop where UZDoom's do and every client, and a late joiner, holds each at the server's floor and ceiling.
//
// usage:  node scenarios/netlinespecials.mjs
import { runScenarioIfMain, compareNetplay } from "../src/template.mjs";
import { who, result, NET_CONFIGS, addPlayerStarts } from "../src/netacs.mjs";
import { addClient } from "../src/netplay.mjs";
import { CASES, TAG, UZDOOM_HEIGHTS, buildSpecialsMap, buildScript, STRINGS } from "./linespecials.mjs";
import { wad, mapLumps } from "../src/udmf.mjs";
import { acsScripts, SCRIPT } from "../src/acs.mjs";
import * as cap from "../src/capture.mjs";

// [Doruk-Aksoy] Where players 2 to 4 start, clear of the barrels.
export const STARTS = [[48, 160], [48, 600], [160, 600]];

export function buildNetSpecialsWad() {
  const m = buildSpecialsMap();
  addPlayerStarts(m, STARTS);
  return wad(mapLumps("MAP01", m, { behavior: acsScripts([{ code: buildScript(), type: SCRIPT.CLOSED, number: 1 }], STRINGS) }));
}

// [Doruk-Aksoy] Each case's [floor, ceiling] from a machine's world.sectorstate, its sector the case's tag (the room is sector 0).
export function heightsOf(rows) {
  const byIndex = new Map((rows || []).map((r) => [r.i, r]));
  return CASES.map((_, i) => { const r = byIndex.get(TAG(i)); return r ? [r.floor, r.ceiling] : null; });
}

// [Doruk-Aksoy] What is wrong with one machine's heights against the reference's, case by case.
export function judgeMachine(got, want) {
  return CASES.flatMap((c, i) => (got[i] && got[i][0] === want[i][0] && got[i][1] === want[i][1]) ? []
    : [`${c.name} (${c.special}) holds ${got[i] ? got[i].join(" ") : "nothing"}, not ${want[i].join(" ")}`]);
}

export async function judgeNetplay(set, label, opts, deps = {}) {
  const { exec = cap.exec, waitTics = cap.waitTics, join = addClient } = deps;
  const sc = set.server.c;
  const rows = async (m) => (await m.c.rpc("world.sectorstate", { first: 0, count: CASES.length + 1 }).catch(() => null))?.sectors;
  await waitTics(sc, 35);
  await exec(sc, "puke 1", { quietMs: 100 });
  await waitTics(sc, 140);
  const server = heightsOf(await rows(set.server));
  const faults = judgeMachine(server, UZDOOM_HEIGHTS).map((f) => `the server: ${f}`);
  const joiner = await join(set, { role: "latejoin" });
  await waitTics(sc, 35);
  for (const m of new Set([...set.clients, joiner])) faults.push(...judgeMachine(heightsOf(await rows(m)), server).map((f) => `${who(m)}: ${f}`));
  return result(label, faults, "the server's sectors stop where UZDoom's do, and every client and a late joiner holds each at the server's heights");
}

export const CONFIGS = NET_CONFIGS;

runScenarioIfMain(import.meta.url, () => ({ name: "netlinespecials", wad: buildNetSpecialsWad(), maps: ["MAP01"], configs: CONFIGS, judgeNetplay }), compareNetplay);
