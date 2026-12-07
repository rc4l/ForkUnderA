// [Kaori-Chani] A survival map reset with a sound playing on an actor the round spawned, which the
// reset destroys after StopAllSoundsOnThing: exit 0 when every client that played the sound has
// stopped it after the reset, where from level 2 it played on the mirror the stop never reached.
//
// usage:  node scenarios/netresetsound.mjs
import { UdmfMap, wad, mapLumps, pk3 } from "../src/udmf.mjs";
import { acsScripts, callFunc, ACSF, PCD, SCRIPT } from "../src/acs.mjs";
import { runScenarioIfMain, compareNetplay } from "../src/template.mjs";
import * as cap from "../src/capture.mjs";
import { who, result, addPlayerStarts } from "../src/netacs.mjs";
import { SNAP_SERVER_CVARS, LEGACY_SERVER_CVARS } from "../src/netplay.mjs";
import { silentWav } from "./netmusic.mjs";

export const SOUND = "zx/hum", SOUND_SECONDS = 10;
export const STRINGS = [SOUND];
export const SNDINFO = `${SOUND} zxhum\n`;
// [Kaori-Chani] Thing_Spawn (spot, spawn number, angle, new tid), 125 ExplosiveBarrel's number.
export const THING_SPAWN = 135, BARREL_SPAWN = 125, MAP_SPOT = 9001;
export const SPOT = 30, HUMMER = 31, CHAN_VOICE = 2;

// [Kaori-Chani] Script 1 spawns the barrel; script 2, a second later so its mirror is there, plays
// the long sound on it, which the reset's StopAllSoundsOnThing must cut.
export const SCRIPTS = [
  { number: 1, type: SCRIPT.CLOSED, code: [PCD.PUSHNUMBER, SPOT, PCD.PUSHNUMBER, BARREL_SPAWN,
    PCD.PUSHNUMBER, 0, PCD.PUSHNUMBER, HUMMER, PCD.LSPEC1 + 3, THING_SPAWN, PCD.TERMINATE] },
  { number: 2, type: SCRIPT.CLOSED,
    code: [...callFunc(ACSF.PlaySound, [HUMMER, 0, CHAN_VOICE]), PCD.DROP, PCD.TERMINATE] },
];

export function buildResetSoundMap() {
  const m = new UdmfMap();
  m.room(0, 0, 1024, 512, { heightfloor: 0, heightceiling: 256, texturefloor: "FLOOR4_8",
    textureceiling: "CEIL3_5", lightlevel: 192 }, () => ({ side: { texturemiddle: "STARTAN2" } }));
  m.thing({ x: 64, y: 256, angle: 0, type: 1 });
  addPlayerStarts(m, [[64, 64], [64, 448], [160, 448]]);
  m.thing({ x: 200, y: 256, angle: 0, type: MAP_SPOT, id: SPOT });
  return m;
}

export function buildResetSoundPk3() {
  const behavior = acsScripts(SCRIPTS, STRINGS);
  return pk3([
    { name: "maps/MAP01.wad", data: wad(mapLumps("MAP01", buildResetSoundMap(), { behavior })) },
    { name: "sndinfo.txt", data: SNDINFO },
    { name: "sounds/zxhum.wav", data: silentWav(SOUND_SECONDS) },
  ]);
}

// [Kaori-Chani] How many of a client's channels play the sound, by its listsoundchannels.
export const playing = (text) => [...String(text).matchAll(/^zx\/hum at \(/gm)].length;

// [Kaori-Chani] A client's faults: the sound playing before the reset, so the test means something,
// and stopped after it.
export function soundFaults(before, after) {
  if (before === 0) return ["the sound never played before the reset"];
  return after === 0 ? [] : [`${SOUND} still plays on ${after} channel(s) after the reset`];
}

export async function judgeNetplay(set, label) {
  const sc = set.server.c;
  const channels = async (m) => playing(await cap.exec(m.c, "listsoundchannels", { quietMs: 300 }));
  await cap.waitTics(sc, 35);
  await cap.exec(sc, "puke 1", { quietMs: 100 });
  await cap.waitTics(sc, 35);
  await cap.exec(sc, "puke 2", { quietMs: 100 });
  await cap.waitTics(sc, 20);
  const before = [];
  for (const m of set.clients) before.push(await channels(m));
  await cap.exec(sc, "resetmap");
  await cap.waitTics(sc, 20);
  const faults = [];
  for (const [k, m] of set.clients.entries())
    faults.push(...soundFaults(before[k], await channels(m)).map((f) => `${who(m)}: ${f}`));
  return result(label, faults, `every client stopped ${SOUND} at the reset`);
}

// [Kaori-Chani] Survival, whose reset destroys what the round spawned.
const SURVIVAL = { survival: 1, sv_survivalcountdowntime: 600 };
export const CONFIGS = [
  { name: "legacy", players: 1, observers: 1,
    serverCvars: { ...LEGACY_SERVER_CVARS, ...SURVIVAL } },
  { name: "snap", players: 1, observers: 1, serverCvars: { ...SNAP_SERVER_CVARS, ...SURVIVAL } },
  { name: "snap3", players: 1, observers: 1,
    serverCvars: { ...SNAP_SERVER_CVARS, ...SURVIVAL, fua_snap_nolegacy: 3 } },
];

runScenarioIfMain(import.meta.url, () => ({ name: "netresetsound", wad: buildResetSoundPk3(),
  maps: ["MAP01"], configs: CONFIGS, judgeNetplay }), compareNetplay);
