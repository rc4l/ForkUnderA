// [MGOOOOOO] Wind over deep water with a monster wading in it under compat_mbfmonstermove, which lets wind move monsters: exit 0 when the engine lives and the imp drifts, as in UZDoom, where reading a player's eyes from it crashed.
//
// usage:  node scenarios/windwater.mjs [port]
import { UdmfMap, wad, mapLumps } from "../src/udmf.mjs";
import { runScenarioIfMain, compareEachLaunch } from "../src/template.mjs";
import { SPECIAL } from "../src/doomnums.mjs";
import * as cap from "../src/capture.mjs";

const POOL = 1, SECTOR_SET_WIND = 218, PUSH = 0x1000, IMP = 3001;
const ROOM = { heightfloor: 0, heightceiling: 256, texturefloor: "FLOOR4_8", textureceiling: "CEIL3_5", lightlevel: 192 };
const WALLS = { texturemiddle: "STARTAN2" };

// [MGOOOOOO] The whole room is the pool, its water 64 units deep, with wind blowing east over it.
export function buildWindWaterWad() {
  const m = new UdmfMap();
  m.room(0, 0, 1024, 512, { ...ROOM, id: POOL, special: PUSH }, (edge) => ({ side: WALLS, line: edge === "south" ? { special: SECTOR_SET_WIND, arg0: POOL, arg1: 48, arg2: 0 } : {} }));
  m.room(2048, 0, 2112, 64, { ...ROOM, heightfloor: 64 }, (edge) => ({ side: WALLS, line: edge === "south" ? { special: SPECIAL.Transfer_Heights, arg0: POOL, arg1: 0 } : {} }));
  m.thing({ x: 512, y: 64, angle: 90, type: 1 });
  m.thing({ x: 256, y: 384, angle: 90, type: IMP, ambush: true });
  return wad(mapLumps("MAP01", m));
}

// [MGOOOOOO] The verdict: the engine up and the imp blown at least `need` units east.
export function judgeWindWater(label, { alive, from, to }, need = 16) {
  if (!alive) return { line: `FAIL ${label}: the engine died with a monster in the windy water`, failed: 1 };
  if (from === null || to === null) return { line: `FAIL ${label}: no imp to read`, failed: 1 };
  if (!(to - from >= need)) return { line: `FAIL ${label}: the wind moved the imp ${(to - from).toFixed(1)} units, not ${need} or more`, failed: 1 };
  return { line: `PASS ${label}: the wind moved the wading imp ${(to - from).toFixed(1)} units`, failed: 0 };
}

export async function judgeLaunch(c, inst, label) {
  const impX = async () => ((await c.rpc("world.actors", { all: true }).catch(() => null))?.actors || []).find((a) => a.c === "DoomImp")?.x ?? null;
  const from = await impX();
  await cap.exec(c, "compat_mbfmonstermove 1").catch(() => {});
  await cap.waitTics(c, 70).catch(() => {});
  const to = await impX();
  const alive = Boolean(await c.rpc("sim.tic", {}).catch(() => null));
  return judgeWindWater(label, { alive, from, to });
}

runScenarioIfMain(import.meta.url, () => ({ name: "windwater", wad: buildWindWaterWad(), maps: ["MAP01"], sides: [{ name: "vk", launchCvars: { sv_nomonsters: 0 } }], judgeLaunch }), compareEachLaunch);
