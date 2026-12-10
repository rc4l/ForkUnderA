// [Kaori-Chani] Four hummers loop on CHAN_VOICE until the server kills them in one tic, their death
// sound held to one by $limit: no client still plays a hum, and none warns of a missing actor.
//
// usage:  node scenarios/netloopcrowd.mjs
import { Buffer } from "node:buffer";
import { UdmfMap, wad, mapLumps, pk3 } from "../src/udmf.mjs";
import { acsScripts, callSpecial, PCD, SCRIPT } from "../src/acs.mjs";
import { SPECIAL } from "../src/doomnums.mjs";
import { runScenarioIfMain, compareNetplay } from "../src/template.mjs";
import * as cap from "../src/capture.mjs";
import { who, result, addPlayerStarts } from "../src/netacs.mjs";
import { SNAP_SERVER_CVARS, LEGACY_SERVER_CVARS, readEngineLog } from "../src/netplay.mjs";
import { silentWav } from "./netmusic.mjs";

export const HUMMER = "ZxCrowdHummer", HUMMER_ED = 20495, HUMMER_TID = 52;
export const HUM = "zx/crowdhum", DEATH = "zx/crowddeath";
// [Kaori-Chani] Muted, and with the warnings a client prints only when asked.
export const CLIENT_CVARS = { snd_sfxvolume: 0, cl_showwarnings: 1 };
// [Kaori-Chani] Four hummers well inside the death sound's 256-unit limit range of each other.
export const HUMMER_SPOTS = [[224, 224], [224, 288], [288, 224], [288, 288]];
// [Kaori-Chani] The player's start, then the starts the observers take by player number: one
// inside the 4096 cull, which holds mirrors, and past it, where only kept loops are.
export const NEAR_START = [64, 256], MID_START = [2400, 256];
export const FAR_STARTS = [[4960, 256], [4960, 384]];
export const LIMIT_RANGE = 256, CULL_DIST = 4096;

// [Kaori-Chani] The hum and the death sound are heard everywhere (FULLVOLDEATH makes A_Scream's
// ATTN_NONE), so no client is culled from either, and both share CHAN_VOICE.
export const DECORATE = `
Actor ${HUMMER} ${HUMMER_ED}
{
  Health 1
  Radius 16
  Height 56
  +SHOOTABLE
  +SOLID
  +FULLVOLDEATH
  DeathSound "${DEATH}"
  States
  {
  Spawn:
    TROO A 1
    TROO A 1 A_PlaySound("${HUM}", CHAN_VOICE, 1.0, true, ATTN_NONE)
    TROO A -1
    Stop
  Death:
    TROO I 8 A_Scream
    TROO J -1
    Stop
  }
}
`;

// [Kaori-Chani] Each sound has its own lump, and the death sound plays once near itself.
export const SNDINFO = `${HUM} zxwhum\n${DEATH} zxwdeath\n$limit ${DEATH} 1\n`;

// [Kaori-Chani] Puked on the server: every hummer dies in the one call, leaving its corpse.
export const SCRIPTS = [
  { number: 1, type: SCRIPT.CLOSED,
    code: [...callSpecial(SPECIAL.Thing_Damage, [HUMMER_TID, 1000, 0]), PCD.TERMINATE] },
];

export function buildCrowdMap() {
  const m = new UdmfMap();
  m.room(0, 0, 5120, 512, { heightfloor: 0, heightceiling: 128, texturefloor: "FLOOR4_8",
    textureceiling: "CEIL3_5", lightlevel: 192 }, () => ({ side: { texturemiddle: "STARTAN2" } }));
  m.thing({ x: NEAR_START[0], y: NEAR_START[1], angle: 0, type: 1 });
  addPlayerStarts(m, [MID_START, ...FAR_STARTS]);
  for (const [x, y] of HUMMER_SPOTS)
    m.thing({ x, y, angle: 180, type: HUMMER_ED, id: HUMMER_TID });
  return m;
}

export function buildCrowdPk3() {
  const behavior = acsScripts(SCRIPTS, []);
  return pk3([
    { name: "maps/MAP01.wad", data: wad(mapLumps("MAP01", buildCrowdMap(), { behavior })) },
    { name: "sounds/zxwhum.wav", data: silentWav(2) },
    { name: "sounds/zxwdeath.wav", data: silentWav(1) },
    { name: "SNDINFO", data: Buffer.from(SNDINFO, "latin1") },
    { name: "DECORATE", data: Buffer.from(DECORATE, "latin1") },
  ]);
}

// [Kaori-Chani] How many channels play a hum, by a machine's listsoundchannels.
export const humming = (text) =>
  [...String(text).matchAll(/^zx\/crowdhum at \(/gm)].length;

// [Kaori-Chani] How often a log says a sound command found no actor, stock's warning.
export const warned = (text) =>
  [...String(text).matchAll(/SoundActor: couldn't find actor: /g)].length;

// [Kaori-Chani] A client's faults: every hum before the deaths where it must hear them, none after,
// and no missing-actor warning from the deaths.
export function crowdFaults(name, { before, after, warnings, mustHear }) {
  const faults = [];
  if (mustHear && (before !== HUMMER_SPOTS.length))
    faults.push(`${name} played ${HUM} on ${before} channel(s) before the deaths, `
      + `not ${HUMMER_SPOTS.length}`);
  if (after > 0) faults.push(`${name} still plays ${HUM} on ${after} channel(s) after the deaths`);
  if (warnings > 0)
    faults.push(`${name} warned "couldn't find actor" ${warnings} time(s) at the deaths`);
  return faults;
}

// [Kaori-Chani] Whether a client must hear the hums before the deaths: every client at legacy; at
// level 3 one past the cull holds them kept, unheard, and is the one whose warning is judged.
export const mustHear = (configName, before) => (configName !== "snap3") || (before !== 0);

export async function judgeNetplay(set, label, { config }) {
  const sc = set.server.c;
  const listed = async (m) => humming(await cap.exec(m.c, "listsoundchannels", { quietMs: 300 }));
  // [Kaori-Chani] Two seconds in, so every hum has started, a level-3 one on its mirror.
  await cap.waitTics(sc, 70);
  const before = [];
  for (const m of set.clients) before.push(await listed(m));
  const from = set.clients.map((m) => readEngineLog(m.inst).length);
  await cap.exec(sc, "puke 1", { quietMs: 100 });
  await cap.waitTics(sc, 35);
  const faults = [];
  for (const [k, m] of set.clients.entries()) {
    const warnings = warned(readEngineLog(m.inst).slice(from[k]));
    faults.push(...crowdFaults(`${who(m)} ${k + 1}`, { before: before[k], after: await listed(m),
      warnings, mustHear: mustHear(config.name, before[k]) }));
  }
  // [Kaori-Chani] At level 3 a client past the cull, so a kept loop's cut is judged at all.
  if ((config.name === "snap3") && !before.includes(0))
    faults.push("no client was past the cull, so no kept loop was cut");
  return result(label, faults, `no client plays ${HUM} after the deaths, and none warns of a `
    + "missing actor");
}

// [Kaori-Chani] Legacy, then level 3, each with a player and two observers, one past the cull.
export const CONFIGS = [
  { name: "legacy", players: 1, observers: 2, clientCvars: CLIENT_CVARS,
    serverCvars: LEGACY_SERVER_CVARS },
  { name: "snap3", players: 1, observers: 2, clientCvars: CLIENT_CVARS,
    serverCvars: { ...SNAP_SERVER_CVARS, fua_snap_nolegacy: 3 } },
];

runScenarioIfMain(import.meta.url, () => ({ name: "netloopcrowd", wad: buildCrowdPk3(),
  maps: ["MAP01"], configs: CONFIGS, judgeNetplay }), compareNetplay);
