// [Doruk-Aksoy] MBF21 projectile groups the UZDoom way: exit 0 when a DeHackEd "Projectile group = 0" is no group (a shot between two kinds
// of thing hurts), a shared group 3 spares its own under normal infighting, and under totalinfighting every shot hurts, the group included,
// each read by ACS on the game's own side, offline and on a server.
//
// usage:  node scenarios/mbfgroups.mjs
import { UdmfMap, wad, mapLumps, pk3 } from "../src/udmf.mjs";
import { acsScripts, checksScript, counterValue, judgeChecksCounter, PCD } from "../src/acs.mjs";
import { runScenarioIfMain, compareOfflineAndOnline, MUTE } from "../src/template.mjs";
import * as cap from "../src/capture.mjs";
import { addPlayerStarts, result } from "../src/netacs.mjs";
import { SNAP_SERVER_CVARS } from "../src/netplay.mjs";

export const COUNTER_CVAR = "zx_mbfgroups";
export const STRINGS = [COUNTER_CVAR];
export const TID = { zeroVictim: 21, sharedVictim: 22 };
const APROP_HEALTH = 0, HEALTH = 1000;
const FIX = (units) => units * 65536;

// [Doruk-Aksoy] DSDHacked shooters fire thing 162 east every 20 tics through SpawnObject, each at a victim of another kind 128 units ahead.
export const DEHACKED = [
  "Patch File for DeHackEd v3.0", "", "Doom version = 2021", "Patch format = 6", "",
  ...[[160, 20380, 0, 1130], [161, 20381, 0, 1133], [163, 20382, 3, 1130], [164, 20383, 3, 1133]].flatMap(([n, id, group, frame]) => [
    `Thing ${n}`, `ID # = ${id}`, "Bits = SOLID+SHOOTABLE", `Hit points = ${HEALTH}`, `Width = ${FIX(20)}`, `Height = ${FIX(56)}`,
    `Projectile group = ${group}`, `Initial frame = ${frame}`, ""]),
  "Thing 162", "Bits = MISSILE+NOGRAVITY+NOBLOCKMAP+DROPOFF", "Missile damage = 1", `Width = ${FIX(6)}`, `Height = ${FIX(8)}`, "Initial frame = 1133", "",
  "Frame 1130", "Duration = 20", "Next frame = 1131", "",
  "Frame 1131", "Duration = 1", "Next frame = 1130", "Args1 = 162", `Args3 = ${FIX(32)}`, `Args5 = ${FIX(24)}`, `Args6 = ${FIX(10)}`, "",
  "Frame 1133", "Duration = -1", "Next frame = 1133", "",
  "[CODEPTR]", "FRAME 1131 = SpawnObject", "",
].join("\n");

export const READ = {
  hurt: (tid) => [PCD.PUSHNUMBER, tid, PCD.PUSHNUMBER, APROP_HEALTH, PCD.GETACTORPROPERTY, PCD.PUSHNUMBER, HEALTH, PCD.LT],
};
// [Doruk-Aksoy] Each map's pairs and checks: [what, kind, arg, want].
export const MAPS = {
  MAP01: {
    pairs: [[20380, 20381, 512, TID.zeroVictim], [20382, 20383, 768, TID.sharedVictim]],
    checks: [["Projectile group = 0 is no group, so another kind's shot hurts", "hurt", TID.zeroVictim, 1],
      ["a shared projectile group 3 spares its own", "hurt", TID.sharedVictim, 0]],
  },
  MAP02: {
    totalinfighting: true,
    pairs: [[20382, 20383, 768, TID.sharedVictim]],
    checks: [["under totalinfighting a shared projectile group's shot hurts", "hurt", TID.sharedVictim, 1]],
  },
};
export const MAPINFO = Object.entries(MAPS).map(([name, map]) => `map ${name} "${name}"\n{\n${map.totalinfighting ? "  totalinfighting\n" : ""}}\n`).join("\n");

export function buildGroupsMap(name) {
  const m = new UdmfMap();
  m.room(0, 0, 1024, 1024, { heightfloor: 0, heightceiling: 256, texturefloor: "FLOOR4_8", textureceiling: "CEIL3_5", lightlevel: 192 },
    () => ({ side: { texturemiddle: "STARTAN2" } }));
  m.thing({ x: 768, y: 128, angle: 90, type: 1 });
  addPlayerStarts(m, [[640, 128], [896, 128]]);
  for (const [shooter, victim, y, tid] of MAPS[name].pairs) {
    m.thing({ x: 192, y, angle: 0, type: shooter });
    m.thing({ x: 320, y, angle: 180, type: victim, id: tid });
  }
  return m;
}

export function buildGroupsPk3() {
  return pk3([
    ...Object.keys(MAPS).map((name) => ({ name: `maps/${name}.wad`,
      data: wad(mapLumps(name, buildGroupsMap(name), { behavior: acsScripts([{ code: checksScript(MAPS[name].checks, READ), open: false, number: 1 }], STRINGS) })) })),
    { name: "dehacked.txt", data: DEHACKED },
    { name: "mapinfo.txt", data: MAPINFO },
    { name: "cvarinfo.txt", data: `server int ${COUNTER_CVAR} = 0;\n` },
  ]);
}

// [Doruk-Aksoy] Lets the shooters fire for three seconds, then pukes the map's checks and reads the counter.
async function runChecks(c, mapName, deps) {
  const { waitTics = cap.waitTics, exec = (cc, text) => cap.exec(cc, text, { quietMs: 400 }) } = deps;
  await waitTics(c, 105);
  await exec(c, "puke 1");
  await waitTics(c, 3);
  return judgeChecksCounter(MAPS[mapName].checks, counterValue(await exec(c, COUNTER_CVAR), COUNTER_CVAR));
}

export async function judgeLaunch(c, inst, label, files = {}, deps = {}) {
  const faults = await runChecks(c, /MAP\d\d/.exec(label)[0], deps);
  return faults.length ? { line: `FAIL ${label}: ${faults.join("; ")}`, failed: 1 }
    : { line: `PASS ${label}: every shot hurt or spared as UZDoom's projectile groups say`, failed: 0 };
}

export async function judgeNetplay(set, label, deps = {}) {
  const faults = (await runChecks(set.server.c, deps.map || /MAP\d\d/.exec(label)[0], deps)).map((f) => `the server: ${f}`);
  return result(label, faults, "every shot hurt or spared on the server as UZDoom's projectile groups say");
}

export const SIDES = [{ name: "vk", launchCvars: { ...MUTE } }];
export const CONFIGS = [{ name: "lan", players: 1, observers: 1 }, { name: "snap", players: 1, observers: 1, serverCvars: SNAP_SERVER_CVARS }];

runScenarioIfMain(import.meta.url, () => ({ name: "mbfgroups", wad: buildGroupsPk3(), maps: Object.keys(MAPS), sides: SIDES, configs: CONFIGS, judgeLaunch, judgeNetplay }),
  compareOfflineAndOnline);
