// [Kaori-Chani] A dormant continuous AmbientSound the server's scripts switch on, then off: exit
// 0 when every client that played its loop has stopped it, where from level 2 the loop played on
// the mirror and the server's stop, sent for a player alone, never reached it.
//
// usage:  node scenarios/netambient.mjs
import { UdmfMap, wad, mapLumps, pk3 } from "../src/udmf.mjs";
import { acsScripts, callSpecial, PCD, SCRIPT } from "../src/acs.mjs";
import { SPECIAL, THING } from "../src/doomnums.mjs";
import { runScenarioIfMain, compareNetplay } from "../src/template.mjs";
import * as cap from "../src/capture.mjs";
import { who, result, addPlayerStarts } from "../src/netacs.mjs";
import { SNAP_SERVER_CVARS, LEGACY_SERVER_CVARS } from "../src/netplay.mjs";
import { silentWav } from "./netmusic.mjs";

export const SOUND = "zx/hum", AMBIENT = 1, AMBIENT_TID = 40;
// [Kaori-Chani] Ambient sound 1 plays the hum as a looping point sound, at full volume.
export const SNDINFO = `${SOUND} zxhum\n$ambient ${AMBIENT} ${SOUND} point continuous 1.0\n`;
// [Kaori-Chani] A few steps in front of the starts, so every listener hears it.
export const AMBIENT_SPOT = [320, 256];

// [Kaori-Chani] Puked on the server: script 1 switches the ambient sound on, script 2 off.
export const SCRIPTS = [
  { number: 1, type: SCRIPT.CLOSED,
    code: [...callSpecial(SPECIAL.Thing_Activate, [AMBIENT_TID]), PCD.TERMINATE] },
  { number: 2, type: SCRIPT.CLOSED,
    code: [...callSpecial(SPECIAL.Thing_Deactivate, [AMBIENT_TID]), PCD.TERMINATE] },
];

export function buildAmbientMap() {
  const m = new UdmfMap();
  m.room(0, 0, 1024, 512, { heightfloor: 0, heightceiling: 256, texturefloor: "FLOOR4_8",
    textureceiling: "CEIL3_5", lightlevel: 192 }, () => ({ side: { texturemiddle: "STARTAN2" } }));
  m.thing({ x: 64, y: 256, angle: 0, type: 1 });
  addPlayerStarts(m, [[64, 64], [64, 448], [160, 448]]);
  m.thing({ x: AMBIENT_SPOT[0], y: AMBIENT_SPOT[1], angle: 0, type: THING.AmbientSound,
    id: AMBIENT_TID, arg0: AMBIENT, dormant: true });
  return m;
}

export function buildAmbientPk3() {
  const behavior = acsScripts(SCRIPTS, []);
  return pk3([
    { name: "maps/MAP01.wad", data: wad(mapLumps("MAP01", buildAmbientMap(), { behavior })) },
    { name: "sndinfo.txt", data: SNDINFO },
    { name: "sounds/zxhum.wav", data: silentWav(2) },
  ]);
}

// [Kaori-Chani] How many of a machine's channels play the hum, by its listsoundchannels.
export const playing = (text) => [...String(text).matchAll(/^zx\/hum at \(/gm)].length;

// [Kaori-Chani] A client's faults: the loop playing once switched on, so the test means something,
// and stopped once switched off.
export function ambientFaults(on, off) {
  if (on === 0) return ["the ambient sound never played once switched on"];
  return off === 0 ? [] : [`${SOUND} still plays on ${off} channel(s) once switched off`];
}

export async function judgeNetplay(set, label) {
  const sc = set.server.c;
  const channels = async (m) => playing(await cap.exec(m.c, "listsoundchannels", { quietMs: 300 }));
  await cap.waitTics(sc, 35);
  await cap.exec(sc, "puke 1", { quietMs: 100 });
  await cap.waitTics(sc, 35);
  const on = [];
  for (const m of set.clients) on.push(await channels(m));
  await cap.exec(sc, "puke 2", { quietMs: 100 });
  await cap.waitTics(sc, 20);
  const faults = [];
  for (const [k, m] of set.clients.entries())
    faults.push(...ambientFaults(on[k], await channels(m)).map((f) => `${who(m)}: ${f}`));
  return result(label, faults, `every client stopped ${SOUND} once switched off`);
}

// [Kaori-Chani] Legacy as the control, where each client's own copy plays and stops, then level 3.
export const CONFIGS = [
  { name: "legacy", players: 1, observers: 1, serverCvars: LEGACY_SERVER_CVARS },
  { name: "snap3", players: 1, observers: 1,
    serverCvars: { ...SNAP_SERVER_CVARS, fua_snap_nolegacy: 3 } },
];

runScenarioIfMain(import.meta.url, () => ({ name: "netambient", wad: buildAmbientPk3(),
  maps: ["MAP01"], configs: CONFIGS, judgeNetplay }), compareNetplay);
