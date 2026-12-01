// [Doruk-Aksoy] Sector fog density in a netgame (features/fog-density): the server's script 2 gives one sector a fog density by ACS SetFogDensity and clears another's UDMF one;
// exit 0 when the server holds both and every client and a late joiner hold each sector's density as the server does.
//
// usage:  node scenarios/netsectorfogdensity.mjs
//         fuactl scenarios netsectorfogdensity --side lan --cvar fua_debug_netdrop=232/100   leaves the fog density family unsent, which fails
import { runScenarioIfMain, compareNetplay } from "../src/template.mjs";
import { who, result, NET_CONFIGS, addPlayerStarts } from "../src/netacs.mjs";
import { addClient } from "../src/netplay.mjs";
import { UdmfMap, wad, mapLumps } from "../src/udmf.mjs";
import { acsScripts, callFunc, PCD, SCRIPT } from "../src/acs.mjs";
import * as cap from "../src/capture.mjs";

const SET_FOG_DENSITY = 401;
// [Doruk-Aksoy] Each tagged sector's UDMF density, what script 2 sets it to, and the halved density world.sectorstate reads back afterwards.
export const CASES = [
  { name: "ACS SetFogDensity's 300", tag: 2, udmf: 0, acs: 300, want: 150 },
  { name: "ACS SetFogDensity 0 over UDMF's 400", tag: 3, udmf: 400, acs: 0, want: 0 },
];
export const STARTS = [[96, 64], [160, 64], [224, 64]];

export function buildNetFogWad() {
  const m = new UdmfMap();
  const room = m.room(0, 0, 640, 512, { heightfloor: 0, heightceiling: 192, texturefloor: "FLOOR4_8", textureceiling: "CEIL3_5", lightlevel: 160 },
    () => ({ side: { texturemiddle: "STARTAN2" } }));
  CASES.forEach((c, i) => m.block(128 + i * 256, 256, 256 + i * 256, 384, { heightfloor: 0, heightceiling: 192, texturefloor: "FLOOR4_8", textureceiling: "CEIL3_5",
    lightlevel: 160, fadecolor: 0x406080, id: c.tag, ...(c.udmf ? { fogdensity: c.udmf } : {}) }, room));
  m.thing({ x: 32, y: 64, angle: 90, type: 1 });
  addPlayerStarts(m, STARTS);
  const code = CASES.flatMap((c) => [...callFunc(SET_FOG_DENSITY, [c.tag, c.acs]), PCD.DROP]);
  return wad(mapLumps("MAP01", m, { behavior: acsScripts([{ code: [...code, PCD.TERMINATE], type: SCRIPT.CLOSED, number: 2 }]) }));
}

// [Doruk-Aksoy] Each case's sector's density from a machine's world.sectorstate, sector i + 1 (the room is sector 0).
export function densityOf(rows) {
  const byIndex = new Map((rows || []).map((r) => [r.i, r]));
  return CASES.map((_, i) => { const r = byIndex.get(i + 1); return r && typeof r.fogDensity === "number" ? r.fogDensity : null; });
}

export function judgeMachine(got, want) {
  return CASES.flatMap((c, i) => (got[i] !== null && got[i] === want[i]) ? [] : [`${c.name} holds ${got[i] ?? "nothing"}, not ${want[i]}`]);
}

export async function judgeNetplay(set, label, opts, deps = {}) {
  const { exec = cap.exec, waitTics = cap.waitTics, join = addClient } = deps;
  const sc = set.server.c;
  const rows = async (m) => (await m.c.rpc("world.sectorstate", { first: 0, count: CASES.length + 1 }).catch(() => null))?.sectors;
  // [Doruk-Aksoy] The map's own density first, so the clear below is a change every machine must take.
  await waitTics(sc, 35);
  const before = densityOf(await rows(set.server));
  const faults = judgeMachine(before, CASES.map((c) => c.udmf / 2)).map((f) => `the server before the script: ${f}`);
  await exec(sc, "puke 2", { quietMs: 100 });
  await waitTics(sc, 35);
  const server = densityOf(await rows(set.server));
  faults.push(...judgeMachine(server, CASES.map((c) => c.want)).map((f) => `the server: ${f}`));
  const joiner = await join(set, { role: "latejoin" });
  await waitTics(sc, 35);
  for (const m of new Set([...set.clients, joiner])) faults.push(...judgeMachine(densityOf(await rows(m)), server).map((f) => `${who(m)}: ${f}`));
  return result(label, faults, "the server's densities are the script's, and every client and a late joiner hold each as the server does");
}

export const CONFIGS = NET_CONFIGS;

runScenarioIfMain(import.meta.url, () => ({ name: "netsectorfogdensity", wad: buildNetFogWad(), maps: ["MAP01"], configs: CONFIGS, judgeNetplay }), compareNetplay);
