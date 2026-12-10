// [Kaori-Chani] A hummer loops on CHAN_VOICE until the server kills it, its death sound cutting the
// loop: no client still plays the hum, near or culled from the death sound, nor a late joiner.
//
// usage:  node scenarios/netloopcut.mjs
import { Buffer } from "node:buffer";
import { UdmfMap, wad, mapLumps, pk3 } from "../src/udmf.mjs";
import { acsScripts, callSpecial, PCD, SCRIPT } from "../src/acs.mjs";
import { SPECIAL } from "../src/doomnums.mjs";
import { runScenarioIfMain, compareNetplay } from "../src/template.mjs";
import * as cap from "../src/capture.mjs";
import { who, result, addPlayerStarts } from "../src/netacs.mjs";
import { addClient, SNAP_SERVER_CVARS, LEGACY_SERVER_CVARS } from "../src/netplay.mjs";
import { silentWav } from "./netmusic.mjs";

export const HUMMER = "ZxHummer", HUMMER_ED = 20494, HUMMER_TID = 51;
export const HUM = "zx/cuthum", DEATH = "zx/cutdeath", MUTED = { snd_sfxvolume: 0 };
// [Kaori-Chani] The hummer, the player's start in earshot, and the far starts the observer and the
// late joiner take by player number, past the death sound's 1200 units and inside the 4096 cull.
export const HUMMER_SPOT = [256, 256], NEAR_START = [64, 256];
export const FAR_STARTS = [[2400, 128], [2400, 384], [2400, 256]];
export const EARSHOT = 1200, CULL_DIST = 4096;

// [Kaori-Chani] The hum is heard everywhere, so a culled client's copy is listed while it lasts,
// and the death sound, on the hum's channel, has the normal rolloff.
export const DECORATE = `
Actor ${HUMMER} ${HUMMER_ED}
{
  Health 1
  Radius 16
  Height 56
  +SHOOTABLE
  +SOLID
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

// [Kaori-Chani] Each sound has its own lump, as sounds sharing one are listed under the first.
export const SNDINFO = `${HUM} zxchum\n${DEATH} zxcdeath\n`;

// [Kaori-Chani] Puked on the server: the hummer dies, leaving its corpse.
export const SCRIPTS = [
  { number: 1, type: SCRIPT.CLOSED,
    code: [...callSpecial(SPECIAL.Thing_Damage, [HUMMER_TID, 1000, 0]), PCD.TERMINATE] },
];

export function buildCutMap() {
  const m = new UdmfMap();
  m.room(0, 0, 2560, 512, { heightfloor: 0, heightceiling: 128, texturefloor: "FLOOR4_8",
    textureceiling: "CEIL3_5", lightlevel: 192 }, () => ({ side: { texturemiddle: "STARTAN2" } }));
  m.thing({ x: NEAR_START[0], y: NEAR_START[1], angle: 0, type: 1 });
  addPlayerStarts(m, FAR_STARTS);
  m.thing({ x: HUMMER_SPOT[0], y: HUMMER_SPOT[1], angle: 180, type: HUMMER_ED, id: HUMMER_TID });
  return m;
}

export function buildCutPk3() {
  const behavior = acsScripts(SCRIPTS, []);
  return pk3([
    { name: "maps/MAP01.wad", data: wad(mapLumps("MAP01", buildCutMap(), { behavior })) },
    { name: "sounds/zxchum.wav", data: silentWav(2) },
    { name: "sounds/zxcdeath.wav", data: silentWav(1) },
    { name: "SNDINFO", data: Buffer.from(SNDINFO, "latin1") },
    { name: "DECORATE", data: Buffer.from(DECORATE, "latin1") },
  ]);
}

// [Kaori-Chani] How many channels play the hum, by a machine's listsoundchannels.
export const humming = (text) =>
  [...String(text).matchAll(/^zx\/cuthum at \(/gm)].length;

// [Kaori-Chani] A client's faults: the hum before the death, so the test means something, and none
// after it; a late joiner is judged on the second alone.
export function cutFaults(name, before, after) {
  const faults = [];
  if (before === 0) faults.push(`${name} never played ${HUM} before the death`);
  if (after > 0) faults.push(`${name} still plays ${HUM} on ${after} channel(s) after the death`);
  return faults;
}

export async function judgeNetplay(set, label, { config }) {
  const sc = set.server.c;
  const listed = async (m) => humming(await cap.exec(m.c, "listsoundchannels", { quietMs: 300 }));
  // [Kaori-Chani] Two seconds in, so a level-3 client's kept hum has started on the mirror.
  await cap.waitTics(sc, 70);
  const before = [];
  for (const m of set.clients) before.push(await listed(m));
  await cap.exec(sc, "puke 1", { quietMs: 100 });
  await cap.waitTics(sc, 35);
  const faults = [];
  for (const [k, m] of set.clients.entries())
    faults.push(...cutFaults(who(m), before[k], await listed(m)));
  const late = await addClient(set, { role: "latejoin", cvars: config.clientCvars });
  await cap.waitTics(late.c, 70);
  const joined = await listed(late);
  if (joined > 0) faults.push(`${who(late)} plays ${HUM} on ${joined} channel(s), a loop stopped `
    + "before it joined");
  return result(label, faults, `no client plays ${HUM} after the death, and the late joiner `
    + "never starts it");
}

// [Kaori-Chani] Legacy, whose late joiner the full update still sends the hum, then level 3.
export const CONFIGS = [
  { name: "legacy", players: 1, observers: 1, clientCvars: MUTED,
    serverCvars: LEGACY_SERVER_CVARS },
  { name: "snap3", players: 1, observers: 1, clientCvars: MUTED,
    serverCvars: { ...SNAP_SERVER_CVARS, fua_snap_nolegacy: 3 } },
];

runScenarioIfMain(import.meta.url, () => ({ name: "netloopcut", wad: buildCutPk3(),
  maps: ["MAP01"], configs: CONFIGS, judgeNetplay }), compareNetplay);
