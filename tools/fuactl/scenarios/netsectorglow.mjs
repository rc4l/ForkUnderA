// [Doruk-Aksoy] Sector glow in a netgame (features/sector-glow): the server's script 2 gives one sector a floor glow by ACS SetSectorGlow and another a ceiling glow by
// Sector_SetCeilingGlow (278); exit 0 when the server holds both and every client and a late joiner hold each plane's glow as the server does.
//
// usage:  node scenarios/netsectorglow.mjs
//         fuactl scenarios netsectorglow --side lan --cvar fua_debug_netdrop=232/99   leaves the glow family unsent, which fails
import { runScenarioIfMain, compareNetplay } from "../src/template.mjs";
import { who, result, NET_CONFIGS, addPlayerStarts } from "../src/netacs.mjs";
import { addClient } from "../src/netplay.mjs";
import { UdmfMap, wad, mapLumps } from "../src/udmf.mjs";
import { acsScripts, callFunc, PCD, SCRIPT } from "../src/acs.mjs";
import * as cap from "../src/capture.mjs";

const SET_SECTOR_GLOW = 400;
const SECTOR_SETCEILINGGLOW = 278;
// [Doruk-Aksoy] What script 2 gives each tagged sector, and the glow world.sectorstate reads back (floor colour, height, ceiling colour, height).
export const CASES = [
  { name: "ACS SetSectorGlow's red floor", tag: 2, words: [...callFunc(SET_SECTOR_GLOW, [2, 0, 255, 0, 0, 64]), PCD.DROP], glow: "16711680,64,0,0" },
  { name: "Sector_SetCeilingGlow's blue ceiling", tag: 3,
    words: [PCD.PUSHNUMBER, 3, PCD.PUSHNUMBER, 48, PCD.PUSHNUMBER, 0, PCD.PUSHNUMBER, 0, PCD.PUSHNUMBER, 255, PCD.FUA_LSPEC5EX, SECTOR_SETCEILINGGLOW],
    glow: "0,0,255,48" },
];
export const STARTS = [[96, 64], [160, 64], [224, 64]];

export function buildNetGlowWad() {
  const m = new UdmfMap();
  const room = m.room(0, 0, 640, 512, { heightfloor: 0, heightceiling: 192, texturefloor: "FLOOR4_8", textureceiling: "CEIL3_5", lightlevel: 160 },
    () => ({ side: { texturemiddle: "STARTAN2" } }));
  CASES.forEach((c, i) => m.block(128 + i * 256, 256, 256 + i * 256, 384, { heightfloor: 0, heightceiling: 192, texturefloor: "FLOOR4_8", textureceiling: "CEIL3_5",
    lightlevel: 160, id: c.tag }, room));
  m.thing({ x: 32, y: 64, angle: 90, type: 1 });
  addPlayerStarts(m, STARTS);
  return wad(mapLumps("MAP01", m, { behavior: acsScripts([{ code: [...CASES.flatMap((c) => c.words), PCD.TERMINATE], type: SCRIPT.CLOSED, number: 2 }]) }));
}

// [Doruk-Aksoy] Each case's sector's glow from a machine's world.sectorstate, sector i + 1 (the room is sector 0).
export function glowOf(rows) {
  const byIndex = new Map((rows || []).map((r) => [r.i, r]));
  return CASES.map((_, i) => { const r = byIndex.get(i + 1); return r && r.glow ? r.glow.join(",") : null; });
}

export function judgeMachine(got, want) {
  return CASES.flatMap((c, i) => (got[i] !== null && got[i] === want[i]) ? [] : [`${c.name} holds ${got[i] ?? "nothing"}, not ${want[i]}`]);
}

export async function judgeNetplay(set, label, opts, deps = {}) {
  const { exec = cap.exec, waitTics = cap.waitTics, join = addClient } = deps;
  const sc = set.server.c;
  const rows = async (m) => (await m.c.rpc("world.sectorstate", { first: 0, count: CASES.length + 1 }).catch(() => null))?.sectors;
  await waitTics(sc, 35);
  await exec(sc, "puke 2", { quietMs: 100 });
  await waitTics(sc, 35);
  const server = glowOf(await rows(set.server));
  const faults = judgeMachine(server, CASES.map((c) => c.glow)).map((f) => `the server: ${f}`);
  const joiner = await join(set, { role: "latejoin" });
  await waitTics(sc, 35);
  for (const m of new Set([...set.clients, joiner])) faults.push(...judgeMachine(glowOf(await rows(m)), server).map((f) => `${who(m)}: ${f}`));
  return result(label, faults, "the server's glows are the script's, and every client and a late joiner hold each as the server does");
}

export const CONFIGS = NET_CONFIGS;

runScenarioIfMain(import.meta.url, () => ({ name: "netsectorglow", wad: buildNetGlowWad(), maps: ["MAP01"], configs: CONFIGS, judgeNetplay }), compareNetplay);
