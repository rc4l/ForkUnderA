// [Kaori-Chani] Two AmbientSounds whose args select min and max distances, a loop and a periodic
// one-shot, switched on by the server: every client plays both, where from level 2 none did.
//
// usage:  node scenarios/netambientdist.mjs
import { UdmfMap, wad, mapLumps, pk3 } from "../src/udmf.mjs";
import { acsScripts, callSpecial, PCD, SCRIPT } from "../src/acs.mjs";
import { SPECIAL, THING } from "../src/doomnums.mjs";
import { runScenarioIfMain, compareNetplay } from "../src/template.mjs";
import * as cap from "../src/capture.mjs";
import { who, result, addPlayerStarts } from "../src/netacs.mjs";
import { SNAP_SERVER_CVARS, LEGACY_SERVER_CVARS } from "../src/netplay.mjs";
import { silentWav } from "./netmusic.mjs";

export const AMBIENT_TID = 41, SOUND_SECONDS = 2, PERIOD_SECONDS = 1;
export const MUTED = { snd_sfxvolume: 0 };
// [Kaori-Chani] Each ambient's sound, lump and args: the index, the volume, then min, max and a
// scale, the one-shot's scaled to the loop's 32 and 640.
export const AMBIENTS = [
  { index: 1, sound: "zx/distloop", lump: "zxdloop", mode: "continuous", spot: [256, 256],
    args: [1, 0, 32, 640, 0], distances: [32, 640] },
  { index: 2, sound: "zx/distshot", lump: "zxdshot", mode: `periodic ${PERIOD_SECONDS}.0`,
    spot: [256, 288], args: [2, 0, 16, 320, 2], distances: [32, 640] },
];

// [Kaori-Chani] Each sound has its own lump, as sounds sharing one are listed under the first.
export const SNDINFO = [
  ...AMBIENTS.map((a) => `${a.sound} ${a.lump}`),
  ...AMBIENTS.map((a) => `$ambient ${a.index} ${a.sound} point ${a.mode} 1.0`),
  "",
].join("\n");

// [Kaori-Chani] Puked on the server once every client is in: both ambients switch on together.
export const SCRIPTS = [
  { number: 1, type: SCRIPT.CLOSED,
    code: [...callSpecial(SPECIAL.Thing_Activate, [AMBIENT_TID]), PCD.TERMINATE] },
];

// [Kaori-Chani] One room no wider than the ambients' max distance, so every listener is inside it.
export function buildDistMap() {
  const m = new UdmfMap();
  m.room(0, 0, 512, 512, { heightfloor: 0, heightceiling: 128, texturefloor: "FLOOR4_8",
    textureceiling: "CEIL3_5", lightlevel: 192 }, () => ({ side: { texturemiddle: "STARTAN2" } }));
  m.thing({ x: 64, y: 256, angle: 0, type: 1 });
  addPlayerStarts(m, [[64, 64], [64, 448]]);
  for (const a of AMBIENTS) {
    const [arg0, arg1, arg2, arg3, arg4] = a.args;
    m.thing({ x: a.spot[0], y: a.spot[1], angle: 0, type: THING.AmbientSound, id: AMBIENT_TID,
      arg0, arg1, arg2, arg3, arg4, dormant: true });
  }
  return m;
}

export function buildDistPk3() {
  const behavior = acsScripts(SCRIPTS, []);
  return pk3([
    { name: "maps/MAP01.wad", data: wad(mapLumps("MAP01", buildDistMap(), { behavior })) },
    { name: "sndinfo.txt", data: SNDINFO },
    ...AMBIENTS.map((a) => ({ name: `sounds/${a.lump}.wav`, data: silentWav(SOUND_SECONDS) })),
  ]);
}

// [Kaori-Chani] How many channels play each ambient's sound, by a machine's listsoundchannels.
export function playing(text) {
  const n = new Map(AMBIENTS.map((a) => [a.sound, 0]));
  for (const m of String(text).matchAll(/^(zx\/dist\w+) at \(/gm))
    if (n.has(m[1])) n.set(m[1], n.get(m[1]) + 1);
  return n;
}

// [Kaori-Chani] A client's faults: each ambient's sound it plays no copy of.
export function distFaults(name, n) {
  return AMBIENTS.filter((a) => !(n.get(a.sound) > 0)).map((a) => `${name} plays no ${a.sound}`);
}

export async function judgeNetplay(set, label) {
  const sc = set.server.c;
  await cap.waitTics(sc, 35);
  await cap.exec(sc, "puke 1", { quietMs: 100 });
  // [Kaori-Chani] Past the one-shot's first period, after which one copy always plays.
  await cap.waitTics(sc, 35 * PERIOD_SECONDS + 35);
  const faults = [];
  for (const m of set.clients) {
    const listed = await cap.exec(m.c, "listsoundchannels", { quietMs: 300 });
    faults.push(...distFaults(who(m), playing(listed)));
  }
  return result(label, faults, `every client plays ${AMBIENTS.map((a) => a.sound).join(" and ")}`);
}

// [Kaori-Chani] Legacy as the control, where each client's own copy plays, then level 3.
export const CONFIGS = [
  { name: "legacy", players: 1, observers: 1, clientCvars: MUTED,
    serverCvars: LEGACY_SERVER_CVARS },
  { name: "snap3", players: 1, observers: 1, clientCvars: MUTED,
    serverCvars: { ...SNAP_SERVER_CVARS, fua_snap_nolegacy: 3 } },
];

runScenarioIfMain(import.meta.url, () => ({ name: "netambientdist", wad: buildDistPk3(),
  maps: ["MAP01"], configs: CONFIGS, judgeNetplay }), compareNetplay);
