// [Doruk-Aksoy] Destructible geometry in a netgame (features/destructible): the server's script 2 shoots one of two grouped lines to death, whose death special lowers
// a floor, and damages the room's floor; exit 0 when the server holds each health and the lowered floor, and every client and a late joiner hold them as the server does.
//
// usage:  node scenarios/netdestructible.mjs
//         fuactl scenarios netdestructible --side lan --cvar fua_debug_netdrop=232/101   (or 232/102) leaves a health family unsent, which fails
import { runScenarioIfMain, compareNetplay } from "../src/template.mjs";
import { who, result, NET_CONFIGS, addPlayerStarts } from "../src/netacs.mjs";
import { addClient } from "../src/netplay.mjs";
import { UdmfMap, wad, mapLumps } from "../src/udmf.mjs";
import { acsScripts, callFunc, ACSF, PCD, SCRIPT } from "../src/acs.mjs";
import * as cap from "../src/capture.mjs";

const MAPSPOT = 9001, SPOT_TID = 9, FLOOR_LOWER = 20;
const NORTH = 16384, DOWN = 8192;
// [Doruk-Aksoy] The room is sector 0, the death special's block sector 1; the north wall is line 1 (after the west wall), its group partner the east wall, line 2.
export const LINES = { north: 1, east: 2 };
export const SECTORS = { room: 0, block: 1 };
// [Doruk-Aksoy] What the server must hold after script 2: both grouped lines dead, the room's floor at 25 of 40, the block's floor lowered 32.
export const WANT = { lineHealth: [0, 0], roomFloorHealth: 25, blockFloor: -32 };

export function buildNetDestructibleWad() {
  const m = new UdmfMap();
  const plain = { texturemiddle: "STARTAN2" };
  const room = m.room(0, 0, 640, 512, { heightfloor: 0, heightceiling: 192, texturefloor: "FLOOR4_8", textureceiling: "CEIL3_5", lightlevel: 160, healthfloor: 40 },
    (edge) => edge === "north" ? { side: plain, line: { id: 5, health: 30, healthgroup: 3, special: FLOOR_LOWER, arg0: 2, arg1: 64, arg2: 32, deathspecial: true, monsteractivate: true } }
      : edge === "east" ? { side: plain, line: { id: 6, health: 30, healthgroup: 3 } } : { side: plain });
  const edge = { texturetop: "STARTAN2", texturebottom: "STARTAN2", texturemiddle: "-" };
  m.block(480, 32, 608, 160, { heightfloor: 0, heightceiling: 192, texturefloor: "FLOOR4_8", textureceiling: "CEIL3_5", lightlevel: 160, id: 2 }, room, () => edge, () => edge);
  m.thing({ x: 320, y: 256, angle: 90, type: MAPSPOT, id: SPOT_TID });
  m.thing({ x: 32, y: 64, angle: 90, type: 1 });
  addPlayerStarts(m, [[96, 64], [160, 64], [224, 64]]);
  const code = [...callFunc(ACSF.LineAttack, [SPOT_TID, NORTH, 0, 30]), PCD.DROP, ...callFunc(ACSF.LineAttack, [SPOT_TID, NORTH, DOWN, 15]), PCD.DROP, PCD.TERMINATE];
  return wad(mapLumps("MAP01", m, { behavior: acsScripts([{ code, type: SCRIPT.CLOSED, number: 2 }]) }));
}

// [Doruk-Aksoy] One machine's view: the grouped lines' health, the room floor's health and the block's floor height, from world.linestate and world.sectorstate.
export function viewOf(lineRows, sectorRows) {
  const line = new Map((lineRows || []).map((r) => [r.i, r]));
  const sector = new Map((sectorRows || []).map((r) => [r.i, r]));
  const room = sector.get(SECTORS.room), block = sector.get(SECTORS.block);
  return {
    lineHealth: [LINES.north, LINES.east].map((i) => line.get(i)?.health ?? null),
    roomFloorHealth: room?.health ? room.health[0] : null,
    blockFloor: block ? block.floor : null,
  };
}

export function judgeMachine(got, want) {
  const faults = [];
  if (String(got.lineHealth) !== String(want.lineHealth)) faults.push(`the grouped lines hold ${got.lineHealth}, not ${want.lineHealth}`);
  if (got.roomFloorHealth !== want.roomFloorHealth) faults.push(`the room's floor holds ${got.roomFloorHealth} health, not ${want.roomFloorHealth}`);
  if (got.blockFloor !== want.blockFloor) faults.push(`the death special's floor is at ${got.blockFloor}, not ${want.blockFloor}`);
  return faults;
}

export async function judgeNetplay(set, label, opts, deps = {}) {
  const { exec = cap.exec, waitTics = cap.waitTics, join = addClient } = deps;
  const sc = set.server.c;
  const view = async (m) => viewOf((await m.c.rpc("world.linestate", { first: 0, count: 8 }).catch(() => null))?.lines,
    (await m.c.rpc("world.sectorstate", { first: 0, count: 2 }).catch(() => null))?.sectors);
  await waitTics(sc, 35);
  await exec(sc, "puke 2", { quietMs: 100 });
  await waitTics(sc, 35);
  const server = await view(set.server);
  const faults = judgeMachine(server, WANT).map((f) => `the server: ${f}`);
  const joiner = await join(set, { role: "latejoin" });
  await waitTics(sc, 35);
  for (const m of new Set([...set.clients, joiner])) faults.push(...judgeMachine(await view(m), server).map((f) => `${who(m)}: ${f}`));
  return result(label, faults, "the server holds the shots' health and the death special's floor, and every client and a late joiner hold them as the server does");
}

export const CONFIGS = NET_CONFIGS;

runScenarioIfMain(import.meta.url, () => ({ name: "netdestructible", wad: buildNetDestructibleWad(), maps: ["MAP01"], configs: CONFIGS, judgeNetplay }), compareNetplay);
