// [Doruk-Aksoy] QuakeEx in a netgame (features/quake): the server's script 6 starts a quake on a barrel with every argument set; exit 0 when
// every client holds a quake on that barrel with the server's intensities, wave speeds, flags, falloff, high point, roll and tremor radius,
// which SVC_EARTHQUAKE carried only in part before.
//
// usage:  node scenarios/netacsquake.mjs
import { PCD, SCRIPT } from "../src/acs.mjs";
import { runScenarioIfMain, compareNetplay } from "../src/template.mjs";
import { who, result, NET_CONFIGS, addPlayerStarts } from "../src/netacs.mjs";
import { buildQuakeWad, quakeEx, FULL, BARREL, QF, STRINGS } from "./acsquake.mjs";
import * as cap from "../src/capture.mjs";
import { SNAP_SERVER_CVARS } from "../src/netplay.mjs";

// [Doruk-Aksoy] Script 6's quake: script 1's arguments on the far barrel, ten seconds long so every client still holds it when judged.
export const NET_QUAKE = { ...FULL, duration: 350, flags: QF.WAVE | QF.THREE_D };
export const SCRIPT_NET = [...quakeEx(BARREL.far, NET_QUAKE), PCD.DROP, PCD.TERMINATE];
// [Doruk-Aksoy] Where players 2 to 4 start, clear of the barrels.
export const STARTS = [[64, 64], [64, 448], [160, 448]];

// [Kaori-Chani] Script 7's quake, on a barrel Thing_Spawn makes on a map spot in the same tic, so
// at level 3 the command reaches a client before the barrel's mirror; with the stock quake sound.
export const SAME_TIC = { ...FULL, duration: 300, flags: QF.WAVE | QF.THREE_D };
export const SAME_SPOT = 44, SAME_TID = 45, SAME_AT = [700, 384];
export const QUAKE_SOUND = "world/quake";
export const NET_STRINGS = [...STRINGS, QUAKE_SOUND];
// [Kaori-Chani] Thing_Spawn (spot, spawn number, angle, new tid), 125 ExplosiveBarrel's number.
export const THING_SPAWN = 135, BARREL_SPAWN = 125, MAP_SPOT = 9001;
export const SCRIPT_SAME_TIC = [PCD.PUSHNUMBER, SAME_SPOT, PCD.PUSHNUMBER, BARREL_SPAWN,
  PCD.PUSHNUMBER, 0, PCD.PUSHNUMBER, SAME_TID, PCD.LSPEC1 + 3, THING_SPAWN,
  ...quakeEx(SAME_TID, SAME_TIC, NET_STRINGS.indexOf(QUAKE_SOUND)), PCD.DROP, PCD.TERMINATE];

export function buildNetQuakeWad() {
  return buildQuakeWad({
    withScripts: (s) => [...s, { code: SCRIPT_NET, type: SCRIPT.CLOSED, number: 6 },
      { code: SCRIPT_SAME_TIC, type: SCRIPT.CLOSED, number: 7 }],
    withMap: (m) => {
      addPlayerStarts(m, STARTS);
      m.thing({ x: SAME_AT[0], y: SAME_AT[1], angle: 0, type: MAP_SPOT, id: SAME_SPOT });
    },
    strings: NET_STRINGS,
  });
}

// [Kaori-Chani] How many of a client's channels play the quake's sound, by its listsoundchannels.
export const quakeChannels = (text) => [...String(text).matchAll(/^world\/quake at \(/gm)].length;

// [Doruk-Aksoy] What a client's view needs of the quake, which it must hold as the server does.
export const CARRIED = ["intensity", "wave", "flags", "falloff", "highpoint", "roll", "rollwave", "tremrad", "start"];

// [Doruk-Aksoy] What is wrong with one machine's quakes against the server's: one on the same barrel, each carried field the same.
export function judgeQuake(server, rows) {
  if (!server) return ["the server holds no quake"];
  const q = (rows || []).find((r) => r.netid === server.netid);
  if (!q) return [`no quake on the barrel's net id ${server.netid}`];
  return CARRIED.filter((k) => JSON.stringify(q[k]) !== JSON.stringify(server[k])).map((k) => `its ${k} is ${JSON.stringify(q[k])}, not the server's ${JSON.stringify(server[k])}`);
}

export async function judgeNetplay(set, label, opts, deps = {}) {
  const { exec = cap.exec, waitTics = cap.waitTics } = deps;
  const sc = set.server.c;
  const quakes = async (m) => (await m.c.rpc("world.quakes", {}).catch(() => null))?.quakes;
  await waitTics(sc, 35);
  await exec(sc, "puke 6", { quietMs: 100 });
  await waitTics(sc, 20);
  const server = ((await quakes(set.server)) || []).find((r) => r.start === NET_QUAKE.duration);
  const faults = server ? [] : ["the server: no quake of the script's length"];
  for (const m of set.clients) faults.push(...judgeQuake(server, await quakes(m)).map((f) => `${who(m)}: ${f}`));
  // [Kaori-Chani] The same-tic quake, judged as script 6's, then the channels its sound plays on.
  await exec(sc, "puke 7", { quietMs: 100 });
  await waitTics(sc, 20);
  const same = ((await quakes(set.server)) || []).find((r) => r.start === SAME_TIC.duration);
  if (!same) faults.push("the server: no quake on the spawned barrel");
  else for (const m of set.clients) {
    const own = judgeQuake(same, await quakes(m));
    faults.push(...own.map((f) => `${who(m)}: the same-tic quake: ${f}`));
  }
  const heard = [];
  for (const m of set.clients) {
    const channels = await exec(m.c, "listsoundchannels", { quietMs: 300 });
    heard.push(`${who(m)} ${quakeChannels(channels)}`);
  }
  const r = result(label, faults, "every client holds the server's quake, its waves, falloff, "
    + "high point and roll included, and the quake on a barrel spawned in its tic");
  const note = `NOTE ${label}: channels playing ${QUAKE_SOUND}: ${heard.join(", ")}`;
  return { ...r, lines: [r.line, note] };
}

// [Kaori-Chani] And level 3, where the same-tic barrel is a mirror the command can beat.
export const CONFIGS = [...NET_CONFIGS, { name: "snap3", players: 1, observers: 1,
  serverCvars: { ...SNAP_SERVER_CVARS, fua_snap_nolegacy: 3 } }];

runScenarioIfMain(import.meta.url, () => ({ name: "netacsquake", wad: buildNetQuakeWad(), maps: ["MAP01"], configs: CONFIGS, judgeNetplay }), compareNetplay);
