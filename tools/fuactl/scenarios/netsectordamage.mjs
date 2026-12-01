// [Doruk-Aksoy] The sector damage model in a netgame (features/sector-damage): the server's script 2 sets damage at run time (Sector_SetDamage and
// ACS SetSectorDamage); exit 0 when every client and a late joiner hold each sector's damage fields, which their damage tint reads, as the server does.
//
// usage:  node scenarios/netsectordamage.mjs
//         fuactl scenarios netsectordamage --side lan --cvar fua_debug_netdrop=232/98   leaves the damage family unsent, which fails
import { runScenarioIfMain, compareNetplay } from "../src/template.mjs";
import { who, result, NET_CONFIGS, addPlayerStarts } from "../src/netacs.mjs";
import { addClient } from "../src/netplay.mjs";
import { CASES, PROBES, DECORATE, STRINGS, buildDamageMap, setDamageWords } from "./sectordamage.mjs";
import { wad, mapLumps } from "../src/udmf.mjs";
import { acsScripts, PCD, SCRIPT } from "../src/acs.mjs";
import * as cap from "../src/capture.mjs";

// [Doruk-Aksoy] Where players 2 to 4 start, clear of the damaging sectors.
export const STARTS = [[96, 64], [160, 64], [224, 64]];
const SECTORS = CASES.length + PROBES.length;

export function buildNetDamageWad() {
  const m = buildDamageMap();
  addPlayerStarts(m, STARTS);
  return wad([{ name: "DECORATE", data: Buffer.from(DECORATE, "latin1") },
    ...mapLumps("MAP01", m, { behavior: acsScripts([{ code: [...setDamageWords(), PCD.TERMINATE], type: SCRIPT.CLOSED, number: 2 }], STRINGS) })]);
}

// [Doruk-Aksoy] Each case's and probe's sector damage from a machine's world.sectorstate, sector k + 1 (the room is sector 0).
export function damageOf(rows) {
  const byIndex = new Map((rows || []).map((r) => [r.i, r]));
  return Array.from({ length: SECTORS }, (_, k) => { const r = byIndex.get(k + 1); return r ? `${r.damage} ${r.damageType}` : null; });
}

export const LABELS = [...CASES.map((c) => c.name), ...PROBES.map((p) => p.name)];

// [Doruk-Aksoy] What is wrong with one machine's sector damage against the server's.
export function judgeMachine(got, want) {
  return LABELS.flatMap((l, k) => (got[k] !== null && got[k] === want[k]) ? [] : [`${l} holds ${got[k] ?? "nothing"}, not ${want[k]}`]);
}

// [Doruk-Aksoy] The server's own: the script's sector carries its damage, so the change was made before clients are held to it.
export function judgeServer(damage) {
  const set = CASES.findIndex((c) => c.setDamage);
  return damage[set] && damage[set].startsWith(`${CASES[set].setDamage[0]},`) ? [] : [`the server's ${CASES[set].name} holds ${damage[set]}`];
}

export async function judgeNetplay(set, label, opts, deps = {}) {
  const { exec = cap.exec, waitTics = cap.waitTics, join = addClient } = deps;
  const sc = set.server.c;
  const rows = async (m) => (await m.c.rpc("world.sectorstate", { first: 0, count: SECTORS + 1 }).catch(() => null))?.sectors;
  await waitTics(sc, 35);
  await exec(sc, "puke 2", { quietMs: 100 });
  await waitTics(sc, 35);
  const server = damageOf(await rows(set.server));
  const faults = judgeServer(server);
  const joiner = await join(set, { role: "latejoin" });
  await waitTics(sc, 35);
  for (const m of new Set([...set.clients, joiner])) faults.push(...judgeMachine(damageOf(await rows(m)), server).map((f) => `${who(m)}: ${f}`));
  return result(label, faults, "every client and a late joiner hold each sector's damage as the server does");
}

export const CONFIGS = NET_CONFIGS;

runScenarioIfMain(import.meta.url, () => ({ name: "netsectordamage", wad: buildNetDamageWad(), maps: ["MAP01"], configs: CONFIGS, judgeNetplay }), compareNetplay);
