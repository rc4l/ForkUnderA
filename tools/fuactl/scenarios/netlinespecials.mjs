// [Doruk-Aksoy] Action specials 256 to 284 in a netgame (features/line-specials): the server's script 1 kills the barrels whose death runs each
// special and logs the heights; exit 0 when they are UZDoom's and, once script 2 stopped the crushers and every sector came to rest, each client
// and a late joiner holds each sector at the server's floor and ceiling.
//
// usage:  node scenarios/netlinespecials.mjs
import { runScenarioIfMain, compareNetplay } from "../src/template.mjs";
import { who, result, NET_CONFIGS, addPlayerStarts } from "../src/netacs.mjs";
import { addClient } from "../src/netplay.mjs";
import { READS, LABEL, buildSpecialsMap, specialsWad, parseHeights, judgeHeights, parseHealth, judgeHealth } from "./linespecials.mjs";
import * as cap from "../src/capture.mjs";

// [Doruk-Aksoy] Where players 2 to 4 start, clear of the barrels.
export const STARTS = [[48, 160], [48, 600], [160, 600]];

export function buildNetSpecialsWad() {
  const m = buildSpecialsMap();
  addPlayerStarts(m, STARTS);
  return specialsWad(m, { freeze: true });
}

// [Doruk-Aksoy] Each read's [floor, ceiling] from a machine's world.sectorstate, read k being sector k + 1 (the room is sector 0).
export function heightsOf(rows) {
  const byIndex = new Map((rows || []).map((r) => [r.i, r]));
  return READS.map((_, k) => { const r = byIndex.get(k + 1); return r ? [r.floor, r.ceiling] : null; });
}

// [Doruk-Aksoy] What is wrong with one machine's heights against the reference's, read by read.
// [Doruk-Aksoy] A case marked clientsWhole may hold each plane at the whole unit below the server's, all the legacy plane command carries; a localOnly one is the server's alone.
export function judgeMachine(got, want) {
  const holds = (r, g, w) => g === w || (r.c.clientsWhole === true && g === Math.floor(w));
  return READS.flatMap((r, k) => (r.c.localOnly || (got[k] && holds(r, got[k][0], want[k][0]) && holds(r, got[k][1], want[k][1]))) ? []
    : [`${LABEL(r)} holds ${got[k] ? got[k].join(" ") : "nothing"}, not ${want[k].join(" ")}`]);
}

// [Doruk-Aksoy] Long enough for the slowest mover left, the crushing floor's climb to 150, to arrive.
export const REST_TICS = 175;

export async function judgeNetplay(set, label, opts, deps = {}) {
  const { exec = cap.exec, waitTics = cap.waitTics, join = addClient } = deps;
  const sc = set.server.c;
  const rows = async (m) => (await m.c.rpc("world.sectorstate", { first: 0, count: READS.length + 1 }).catch(() => null))?.sectors;
  await waitTics(sc, 35);
  const log = await exec(sc, "puke 1", { quietMs: 4500, maxMs: 8000 });
  const faults = [...judgeHeights(parseHeights(log)), ...judgeHealth(parseHealth(log))].map((f) => `the server: ${f}`);
  await exec(sc, "puke 2", { quietMs: 100 });
  await waitTics(sc, REST_TICS);
  const server = heightsOf(await rows(set.server));
  const joiner = await join(set, { role: "latejoin" });
  await waitTics(sc, 35);
  for (const m of new Set([...set.clients, joiner])) faults.push(...judgeMachine(heightsOf(await rows(m)), server).map((f) => `${who(m)}: ${f}`));
  return result(label, faults, "the server's sectors stop where UZDoom's do, and at rest every client and a late joiner holds each at the server's heights");
}

export const CONFIGS = NET_CONFIGS;

runScenarioIfMain(import.meta.url, () => ({ name: "netlinespecials", wad: buildNetSpecialsWad(), maps: ["MAP01"], configs: CONFIGS, judgeNetplay }), compareNetplay);
