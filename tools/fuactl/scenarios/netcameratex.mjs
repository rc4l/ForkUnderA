// [Kaori-Chani] SetCameraToTexture in a netgame: exit 0 when every client's camera textures name
// the server's cameras, a map barrel's and one's Thing_Spawn made in the same tic, where a level-3
// client, holding each only as a mirror, left both textures with no camera.
//
// usage:  node scenarios/netcameratex.mjs
import { UdmfMap, wad, mapLumps } from "../src/udmf.mjs";
import { acsScripts, PCD, SCRIPT } from "../src/acs.mjs";
import { runScenarioIfMain, compareNetplay } from "../src/template.mjs";
import * as cap from "../src/capture.mjs";
import { who, result, addPlayerStarts } from "../src/netacs.mjs";
import { SNAP_SERVER_CVARS, LEGACY_SERVER_CVARS } from "../src/netplay.mjs";

export const STRINGS = ["ZXCAMA", "ZXCAMB"];
export const ANIMDEFS = STRINGS.map((t) => `cameratexture ${t} 64 64\n`).join("");
// [Kaori-Chani] The map's barrel, the spot the second is spawned on, and the tid it is given.
export const MAP_CAMERA = 21, SPAWNED_CAMERA = 22, SPOT = 23;
export const FOV = { ZXCAMA: 90, ZXCAMB: 60 };
// [Kaori-Chani] Thing_Spawn (spot, spawn number, angle, new tid), 125 ExplosiveBarrel's number.
export const THING_SPAWN = 135, BARREL_SPAWN = 125, BARREL = 2035, MAP_SPOT = 9001;

const toTexture = (tid, name) => [PCD.PUSHNUMBER, tid, PCD.PUSHNUMBER, STRINGS.indexOf(name),
  PCD.PUSHNUMBER, FOV[name], PCD.SETCAMERATOTEXTURE];
// [Kaori-Chani] Script 1 sets the map barrel's texture; script 2 spawns the second barrel and sets
// its texture in the same tic, so the command reaches a level-3 client before the mirror.
export const SCRIPTS = [
  { number: 1, type: SCRIPT.CLOSED, code: [...toTexture(MAP_CAMERA, "ZXCAMA"), PCD.TERMINATE] },
  { number: 2, type: SCRIPT.CLOSED, code: [PCD.PUSHNUMBER, SPOT, PCD.PUSHNUMBER, BARREL_SPAWN,
    PCD.PUSHNUMBER, 0, PCD.PUSHNUMBER, SPAWNED_CAMERA, PCD.LSPEC1 + 3, THING_SPAWN,
    ...toTexture(SPAWNED_CAMERA, "ZXCAMB"), PCD.TERMINATE] },
];

export function buildCameraTexMap() {
  const m = new UdmfMap();
  m.room(0, 0, 1024, 512, { heightfloor: 0, heightceiling: 256, texturefloor: "FLOOR4_8",
    textureceiling: "CEIL3_5", lightlevel: 192 }, () => ({ side: { texturemiddle: "STARTAN2" } }));
  m.thing({ x: 64, y: 256, angle: 0, type: 1 });
  addPlayerStarts(m, [[64, 64], [64, 448], [160, 448]]);
  m.thing({ x: 512, y: 256, angle: 0, type: BARREL, id: MAP_CAMERA });
  m.thing({ x: 700, y: 256, angle: 0, type: MAP_SPOT, id: SPOT });
  return m;
}

export function buildCameraTexWad() {
  return wad([{ name: "ANIMDEFS", data: Buffer.from(ANIMDEFS, "latin1") },
    ...mapLumps("MAP01", buildCameraTexMap(), { behavior: acsScripts(SCRIPTS, STRINGS) })]);
}

// [Kaori-Chani] What is wrong with a client's camera textures against the server's: each texture's
// camera the same net id, at the same field of view.
export function cameraFaults(server, client) {
  if ((server || []).length !== STRINGS.length)
    return [`the server lists ${(server || []).length} camera textures, not ${STRINGS.length}`];
  const faults = [];
  for (const want of server) {
    const got = (client || []).find((r) => r.texture === want.texture);
    if (!got) faults.push(`${want.texture} has no camera`);
    else if (got.netid !== want.netid || got.fov !== want.fov)
      faults.push(`${want.texture}'s camera is net id ${got.netid} at ${got.fov}, `
        + `not the server's ${want.netid} at ${want.fov}`);
  }
  return faults;
}

export async function judgeNetplay(set, label) {
  const sc = set.server.c;
  const rows = async (m) => (await m.c.rpc("world.cameratextures", {}).catch(() => null))?.textures;
  await cap.waitTics(sc, 35);
  await cap.exec(sc, "puke 1", { quietMs: 100 });
  await cap.exec(sc, "puke 2", { quietMs: 100 });
  await cap.waitTics(sc, 35);
  const server = await rows(set.server);
  const faults = [];
  for (const m of set.clients)
    faults.push(...cameraFaults(server, await rows(m)).map((f) => `${who(m)}: ${f}`));
  return result(label, faults, "every client's camera textures look through the server's "
    + "cameras, the one spawned in the command's tic included");
}

export const CONFIGS = [
  { name: "legacy", players: 1, observers: 1, serverCvars: LEGACY_SERVER_CVARS },
  { name: "snap", players: 1, observers: 1, serverCvars: SNAP_SERVER_CVARS },
  { name: "snap3", players: 1, observers: 1,
    serverCvars: { ...SNAP_SERVER_CVARS, fua_snap_nolegacy: 3 } },
];

runScenarioIfMain(import.meta.url, () => ({ name: "netcameratex", wad: buildCameraTexWad(),
  maps: ["MAP01"], configs: CONFIGS, judgeNetplay }), compareNetplay);
