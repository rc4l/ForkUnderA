// [Doruk-Aksoy] QuakeEx in a netgame (features/quake): the server's script 6 starts a quake on a barrel with every argument set; exit 0 when
// every client holds a quake on that barrel with the server's intensities, wave speeds, flags, falloff, high point, roll and tremor radius,
// which SVC_EARTHQUAKE carried only in part before.
//
// usage:  node scenarios/netacsquake.mjs
import { PCD, SCRIPT } from "../src/acs.mjs";
import { runScenarioIfMain, compareNetplay } from "../src/template.mjs";
import { who, result, NET_CONFIGS, addPlayerStarts } from "../src/netacs.mjs";
import { buildQuakeWad, quakeEx, FULL, BARREL, QF } from "./acsquake.mjs";
import * as cap from "../src/capture.mjs";

// [Doruk-Aksoy] Script 6's quake: script 1's arguments on the far barrel, ten seconds long so every client still holds it when judged.
export const NET_QUAKE = { ...FULL, duration: 350, flags: QF.WAVE | QF.THREE_D };
export const SCRIPT_NET = [...quakeEx(BARREL.far, NET_QUAKE), PCD.DROP, PCD.TERMINATE];
// [Doruk-Aksoy] Where players 2 to 4 start, clear of the barrels.
export const STARTS = [[64, 64], [64, 448], [160, 448]];

export function buildNetQuakeWad() {
  return buildQuakeWad({ withScripts: (s) => [...s, { code: SCRIPT_NET, type: SCRIPT.CLOSED, number: 6 }], withMap: (m) => addPlayerStarts(m, STARTS) });
}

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
  return result(label, faults, "every client holds the server's quake, its waves, falloff, high point and roll included");
}

export const CONFIGS = NET_CONFIGS;

runScenarioIfMain(import.meta.url, () => ({ name: "netacsquake", wad: buildNetQuakeWad(), maps: ["MAP01"], configs: CONFIGS, judgeNetplay }), compareNetplay);
