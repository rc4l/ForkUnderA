// [Kaori-Chani] Loops a client was not in place to hear start: exit 0 when every client plays the
// continuous AmbientSound the map starts, the player the one switched on far away once moved to
// it, and a late joiner the first, where from level 2 a loop went out once, culled by distance.
//
// usage:  node scenarios/netambientjoin.mjs
import { UdmfMap, wad, mapLumps, pk3 } from "../src/udmf.mjs";
import { acsScripts, callSpecial, PCD, SCRIPT } from "../src/acs.mjs";
import { SPECIAL, THING } from "../src/doomnums.mjs";
import { runScenarioIfMain, compareNetplay } from "../src/template.mjs";
import * as cap from "../src/capture.mjs";
import { who, result, addPlayerStarts } from "../src/netacs.mjs";
import { addClient, SNAP_SERVER_CVARS, LEGACY_SERVER_CVARS } from "../src/netplay.mjs";
import { silentWav } from "./netmusic.mjs";

export const HUM = "zx/hum", DRONE = "zx/drone";
// [Kaori-Chani] Ambient sound 1 hums from the map's start, 2 drones once a script switches it on.
export const SNDINFO = `${HUM} zxhum\n${DRONE} zxdrone\n`
  + `$ambient 1 ${HUM} point continuous 1.0\n$ambient 2 ${DRONE} point continuous 1.0\n`;
export const DRONE_TID = 41, SPOT_TID = 50, PLAYER_TID = 60;
// [Kaori-Chani] The hum a few steps from the starts; the drone and the spot beside it about 3,300
// units off, past the 1,200 the default rolloff carries.
export const HUM_SPOT = [320, 256], DRONE_SPOT = [3392, 256], MOVE_SPOT = [3264, 256];

// [Kaori-Chani] The player takes a tid as it enters; script 1 switches the drone on, and script
// 2 moves the player beside it.
export const SCRIPTS = [
  { number: 1, type: SCRIPT.ENTER,
    code: [...callSpecial(SPECIAL.Thing_ChangeTID, [0, PLAYER_TID]), PCD.TERMINATE] },
  { number: 2, type: SCRIPT.CLOSED,
    code: [...callSpecial(SPECIAL.Thing_Activate, [DRONE_TID]), PCD.TERMINATE] },
  { number: 3, type: SCRIPT.CLOSED,
    code: [...callSpecial(SPECIAL.Thing_Move, [PLAYER_TID, SPOT_TID, 1]), PCD.TERMINATE] },
];

export function buildJoinMap() {
  const m = new UdmfMap();
  m.room(0, 0, 3584, 512, { heightfloor: 0, heightceiling: 256, texturefloor: "FLOOR4_8",
    textureceiling: "CEIL3_5", lightlevel: 192 }, () => ({ side: { texturemiddle: "STARTAN2" } }));
  m.thing({ x: 64, y: 256, angle: 0, type: 1 });
  addPlayerStarts(m, [[64, 64], [64, 448], [160, 448]]);
  m.thing({ x: HUM_SPOT[0], y: HUM_SPOT[1], angle: 0, type: THING.AmbientSound, arg0: 1 });
  m.thing({ x: DRONE_SPOT[0], y: DRONE_SPOT[1], angle: 0, type: THING.AmbientSound,
    id: DRONE_TID, arg0: 2, dormant: true });
  m.thing({ x: MOVE_SPOT[0], y: MOVE_SPOT[1], angle: 0, type: THING.MapSpot, id: SPOT_TID });
  return m;
}

export function buildJoinPk3() {
  const behavior = acsScripts(SCRIPTS, []);
  return pk3([
    { name: "maps/MAP01.wad", data: wad(mapLumps("MAP01", buildJoinMap(), { behavior })) },
    { name: "sndinfo.txt", data: SNDINFO },
    { name: "sounds/zxhum.wav", data: silentWav(2) },
    { name: "sounds/zxdrone.wav", data: silentWav(2) },
  ]);
}

// [Kaori-Chani] How many of a machine's channels play a sound, by its listsoundchannels.
export const playing = (text, sound) => String(text).split("\n")
  .filter((line) => line.startsWith(`${sound} at (`)).length;

// [Kaori-Chani] One read's fault: the loop on other than one channel.
export const loopFault = (what, sound, count) =>
  (count === 1 ? [] : [`${what}: ${sound} plays on ${count} channel(s), not 1`]);

export async function judgeNetplay(set, label) {
  const sc = set.server.c;
  const channels = async (m, sound) =>
    playing(await cap.exec(m.c, "listsoundchannels", { quietMs: 300 }), sound);
  const faults = [];
  await cap.waitTics(sc, 35);
  for (const m of set.clients)
    faults.push(...loopFault(`${who(m)}, the map's start`, HUM, await channels(m, HUM)));
  await cap.exec(sc, "puke 2", { quietMs: 100 });
  await cap.waitTics(sc, 35);
  await cap.exec(sc, "puke 3", { quietMs: 100 });
  await cap.waitTics(sc, 35);
  const player = set.clients.find((m) => m.role === "player");
  faults.push(...loopFault(`${who(player)}, moved to the far one`, DRONE,
    await channels(player, DRONE)));
  const late = await addClient(set, { role: "latejoin" });
  await cap.waitTics(late.c, 35);
  faults.push(...loopFault(`${who(late)}, the map's start`, HUM, await channels(late, HUM)));
  return result(label, faults, "every client plays each loop it came in reach of, once");
}

// [Kaori-Chani] Legacy as the control, where each client's own copies play, then level 3.
export const CONFIGS = [
  { name: "legacy", players: 1, observers: 1, serverCvars: LEGACY_SERVER_CVARS },
  { name: "snap3", players: 1, observers: 1,
    serverCvars: { ...SNAP_SERVER_CVARS, fua_snap_nolegacy: 3 } },
];

runScenarioIfMain(import.meta.url, () => ({ name: "netambientjoin", wad: buildJoinPk3(),
  maps: ["MAP01"], configs: CONFIGS, judgeNetplay }), compareNetplay);
