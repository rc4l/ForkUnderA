// [MGOOOOOO] A map reset, which every survival round starts with, gives each sector back the glow and fog density the map began with, as it gives back its light and colour: script 2 changes four sectors, the reset undoes it; exit 0 when every sector is as before the script.
//
// usage:  node scenarios/resetglowfog.mjs [port]
import { UdmfMap, wad, mapLumps } from "../src/udmf.mjs";
import { acsScripts, callFunc, PCD, SCRIPT } from "../src/acs.mjs";
import { runScenarioIfMain, compareEachLaunch } from "../src/template.mjs";
import * as cap from "../src/capture.mjs";

const SET_SECTOR_GLOW = 400, SET_FOG_DENSITY = 401;
const ROOM = { heightfloor: 0, heightceiling: 192, texturefloor: "FLOOR4_8", textureceiling: "CEIL3_5", lightlevel: 160 };
// [MGOOOOOO] Each tagged sector: its map keys, what script 2 does to it, and what world.sectorstate reads at the start and after the script.
export const CASES = [
  { name: "a plain sector's floor glow", tag: 2, keys: {}, words: [...callFunc(SET_SECTOR_GLOW, [2, 0, 255, 0, 0, 64]), PCD.DROP], read: "glow", start: "0,0,0,0", changed: "16711680,64,0,0" },
  { name: "a map's own ceiling glow", tag: 3, keys: { ceilingglowcolor: 0x00ff00, ceilingglowheight: 32.0 }, words: [...callFunc(SET_SECTOR_GLOW, [3, 1, 0, 0, 255, 48]), PCD.DROP],
    read: "glow", start: "0,0,65280,32", changed: "0,0,255,48" },
  { name: "a plain sector's fog density", tag: 4, keys: {}, words: [...callFunc(SET_FOG_DENSITY, [4, 200]), PCD.DROP], read: "fogDensity", start: "0", changed: "100" },
  { name: "a map's own fog density", tag: 5, keys: { fogdensity: 120 }, words: [...callFunc(SET_FOG_DENSITY, [5, 0]), PCD.DROP], read: "fogDensity", start: "60", changed: "0" },
];

export function buildResetGlowFogWad() {
  const m = new UdmfMap();
  const room = m.room(0, 0, 1152, 512, ROOM, () => ({ side: { texturemiddle: "STARTAN2" } }));
  CASES.forEach((c, i) => m.block(128 + i * 256, 256, 256 + i * 256, 384, { ...ROOM, ...c.keys, id: c.tag }, room));
  m.thing({ x: 64, y: 64, angle: 90, type: 1 });
  return wad(mapLumps("MAP01", m, { behavior: acsScripts([{ code: [...CASES.flatMap((c) => c.words), PCD.TERMINATE], type: SCRIPT.CLOSED, number: 2 }]) }));
}

// [MGOOOOOO] What each case's sector reads, sector i + 1 (the room is sector 0).
export function readings(rows) {
  const byIndex = new Map((rows || []).map((r) => [r.i, r]));
  return CASES.map((c, i) => String(byIndex.get(i + 1)?.[c.read] ?? "nothing"));
}

export const judgeReadings = (got, key, when) => CASES.flatMap((c, i) => (got[i] === c[key] ? [] : [`${when}, ${c.name} reads ${got[i]}, not ${c[key]}`]));

export async function judgeLaunch(c, inst, label) {
  const read = async () => readings((await c.rpc("world.sectorstate", { first: 0, count: CASES.length + 1 }))?.sectors);
  await cap.waitTics(c, 15);
  const faults = judgeReadings(await read(), "start", "at the map's start");
  await cap.exec(c, "puke 2");
  await cap.waitTics(c, 10);
  faults.push(...judgeReadings(await read(), "changed", "after the script"));
  await cap.exec(c, "resetmap");
  await cap.waitTics(c, 15);
  faults.push(...judgeReadings(await read(), "start", "after the reset"));
  return faults.length ? { line: `FAIL ${label}: ${faults.join("; ")}`, failed: 1 }
    : { line: `PASS ${label}: the reset gives every sector its glow and fog density back`, failed: 0 };
}

// [MGOOOOOO] Survival, a mode whose maps reset, set before the map loads.
export const SIDES = [{ name: "vk", launchCvars: { survival: 1 } }];

runScenarioIfMain(import.meta.url, () => ({ name: "resetglowfog", wad: buildResetGlowFogWad(), maps: ["MAP01"], sides: SIDES, judgeLaunch }), compareEachLaunch);
