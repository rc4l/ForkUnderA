// [Kaori-Chani] A spectator's own teleport to a tagged sector, which a client runs for itself and
// the server never corrects: exit 0 when the observer, turned spectator, flies east across the
// corridor's teleport line and ends in the tagged room, where a level-3 client found no destination
// and flew on, holding the room's TeleportDest only as a mirror.
//
// usage:  node scenarios/netspecteleport.mjs
import { UdmfMap, wad, mapLumps, pk3 } from "../src/udmf.mjs";
import { runScenarioIfMain, compareNetplay } from "../src/template.mjs";
import * as cap from "../src/capture.mjs";
import { who, result } from "../src/netacs.mjs";
import { SNAP_SERVER_CVARS, LEGACY_SERVER_CVARS } from "../src/netplay.mjs";

// [Kaori-Chani] Teleport (tid, tag) and the TeleportDest's editor number, Doom's own.
export const TELEPORT = 70, TELEPORT_DEST = 14, DEST_TAG = 5;
// [Kaori-Chani] The corridor's west half, its east half past the line, and the tagged room.
export const WEST = 0, EAST = 1, DEST = 2;
export const LINE_X = 512, FLIGHT_TICS = 40;

const ROOM = { heightfloor: 0, heightceiling: 256, texturefloor: "FLOOR4_8",
  textureceiling: "CEIL3_5", lightlevel: 192 };
const WALL = { texturemiddle: "STARTAN2" };

export function buildSpecTeleportMap() {
  const m = new UdmfMap();
  const west = m.sector(ROOM), east = m.sector(ROOM);
  m.wall(0, 0, 0, 256, west, WALL);
  m.wall(0, 256, LINE_X, 256, west, WALL);
  m.wall(LINE_X, 0, 0, 0, west, WALL);
  m.wall(LINE_X, 256, 1536, 256, east, WALL);
  m.wall(1536, 256, 1536, 0, east, WALL);
  m.wall(1536, 0, LINE_X, 0, east, WALL);
  // [Kaori-Chani] Drawn south, so its front faces west, the side a flight east crosses from.
  m.opening(LINE_X, 256, LINE_X, 0, west, east, {}, {}, { special: TELEPORT, arg0: 0,
    arg1: DEST_TAG, playercross: true, repeatspecial: true });
  m.room(0, 1024, 512, 1536, { ...ROOM, id: DEST_TAG }, () => ({ side: WALL }));
  for (const [type, y] of [[1, 64], [2, 112], [3, 160], [4, 208]])
    m.thing({ x: 128, y, angle: 0, type });
  m.thing({ x: 256, y: 1280, angle: 0, type: TELEPORT_DEST });
  return m;
}

export function buildSpecTeleportPk3() {
  return pk3([{ name: "maps/MAP01.wad", data: wad(mapLumps("MAP01", buildSpecTeleportMap())) }]);
}

// [Kaori-Chani] What is wrong with the spectator's camera after its flight east.
export function teleportFaults(cam) {
  if (!cam) return ["the spectating client reports no camera"];
  if (cam.sector === DEST) return [];
  if (cam.sector === EAST)
    return [`the spectator flew across the teleport line to ${cam.x.toFixed(0)},`
      + `${cam.y.toFixed(0)} in the corridor, not into the tagged room`];
  return [`the spectator ended in sector ${cam.sector} at ${cam.x.toFixed(0)},`
    + `${cam.y.toFixed(0)}, short of the teleport line`];
}

export async function judgeNetplay(set, label) {
  const sc = set.server.c;
  const m = set.clients.find((c) => c.role === "observer");
  await cap.exec(m.c, "spectate");
  await cap.waitTics(sc, 35);
  await cap.exec(m.c, "+forward", { quietMs: 60 });
  await cap.waitTics(sc, FLIGHT_TICS);
  await cap.exec(m.c, "-forward", { quietMs: 60 });
  await cap.waitTics(sc, 35);
  const cam = await m.c.rpc("player.camera").catch(() => null);
  const faults = teleportFaults(cam).map((f) => `${who(m)}: ${f}`);
  return result(label, faults, "the spectator's flight east took it through the teleport line "
    + "into the tagged room");
}

export const CONFIGS = [
  { name: "legacy", players: 1, observers: 1, clientCvars: { cl_run: 1 },
    serverCvars: LEGACY_SERVER_CVARS },
  { name: "snap", players: 1, observers: 1, clientCvars: { cl_run: 1 },
    serverCvars: SNAP_SERVER_CVARS },
  { name: "snap3", players: 1, observers: 1, clientCvars: { cl_run: 1 },
    serverCvars: { ...SNAP_SERVER_CVARS, fua_snap_nolegacy: 3 } },
];

runScenarioIfMain(import.meta.url, () => ({ name: "netspecteleport", wad: buildSpecTeleportPk3(),
  maps: ["MAP01"], configs: CONFIGS, judgeNetplay }), compareNetplay);
