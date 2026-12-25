// [Doruk-Aksoy] DeHackEd deaths that call A_Fall twice: exit 0 when a patched monster drops its item once a death and again once raised and killed again,
// while a DECORATE monster still drops at every call, offline and on a server (NT2F_FIN.wad's gibbed chaingunner dropped two chainguns).
//
// usage:  node scenarios/mbfdehdrop.mjs [port]
import { UdmfMap, wad, mapLumps, pk3 } from "../src/udmf.mjs";
import { acsScripts, callSpecial, checksScript, counterValue, judgeChecksCounter, PCD } from "../src/acs.mjs";
import { runScenarioIfMain, compareOfflineAndOnline, MUTE } from "../src/template.mjs";
import { SPECIAL } from "../src/doomnums.mjs";
import * as cap from "../src/capture.mjs";
import { addPlayerStarts, result } from "../src/netacs.mjs";
import { SNAP_SERVER_CVARS } from "../src/netplay.mjs";

export const COUNTER_CVAR = "zx_dehdrop";
export const STRINGS = [COUNTER_CVAR, "Chaingun", "Shotgun", "Clip", "RocketAmmo"];
const S = Object.fromEntries(STRINGS.map((s, i) => [s, i]));
export const TID = { chaingunner: 10, sergeant: 11, zombie: 12, decorate: 13 };
const GIB = 1000;
// [Doruk-Aksoy] Doom's S_SPOS_XDIE1, two frames before the sergeant's own A_Fall.
export const STOCK_GIB = 227;

// [Doruk-Aksoy] The chaingunner and zombie call Fall in two patched frames, as NT2F's chaingunner does, and the sergeant in a patched frame and then its stock one.
export const DEHACKED = [
  "Patch File for DeHackEd v3.0", "", "Doom version = 2021", "Patch format = 6", "",
  "Thing 11 (Chaingunner)", "Exploding frame = 1100", "",
  "Thing 2 (Zombieman)", "Exploding frame = 1100", "",
  "Thing 3 (Shotgun guy)", "Exploding frame = 1103", "",
  "Frame 1100", "Duration = 0", "Next frame = 1101", "",
  "Frame 1101", "Duration = 2", "Next frame = 1102", "",
  "Frame 1102", "Duration = -1", "Next frame = 0", "",
  "Frame 1103", "Duration = 1", `Next frame = ${STOCK_GIB}`, "",
  "[CODEPTR]", "FRAME 1100 = Fall", "FRAME 1101 = Fall", "FRAME 1103 = Fall", "",
].join("\n");

export const DECORATE = `actor ZxTwiceDropper : Demon 20420
{
  DropItem "RocketAmmo"
  States
  {
  Death:
  XDeath:
    SARG I 2 A_NoBlocking
    SARG J 2 A_NoBlocking
    SARG N -1
    Stop
  }
}
`;

export const READ = { count: (name) => [PCD.PUSHNUMBER, S[name], PCD.PUSHNUMBER, 0, PCD.THINGCOUNTNAME] };

// [Doruk-Aksoy] What the map holds once every monster was gibbed and the zombie raised and gibbed again: [what, kind, arg, want].
export const CHECKS = [
  ["two patched A_Falls drop one chaingun", "count", "Chaingun", 1],
  ["a patched A_Fall and a stock one drop one shotgun", "count", "Shotgun", 1],
  ["a monster gibbed, raised and gibbed again drops two clips", "count", "Clip", 2],
  ["a DECORATE monster drops at each of its two A_NoBlockings", "count", "RocketAmmo", 2],
];

export function buildDehDropMap() {
  const m = new UdmfMap();
  m.room(0, 0, 2048, 2048, { heightfloor: 0, heightceiling: 256, texturefloor: "FLOOR4_8", textureceiling: "CEIL3_5", lightlevel: 192 }, () => ({ side: { texturemiddle: "STARTAN2" } }));
  [[65, TID.chaingunner], [9, TID.sergeant], [3004, TID.zombie], [20420, TID.decorate]].forEach(([type, id], i) =>
    m.thing({ x: 256 + i * 512, y: 1800, angle: 90, type, id, ambush: true }));
  m.thing({ x: 1024, y: 128, angle: 90, type: 1 });
  addPlayerStarts(m, [[896, 128], [1152, 128]]);
  return m;
}

const gib = (tid) => callSpecial(SPECIAL.Thing_Damage, [tid, GIB, 0]);

// [Doruk-Aksoy] One script, so the kills, the raise and the second kill are tics apart whatever the console's own delay.
export function killScript(at = 0) {
  const kills = [...Object.values(TID).flatMap(gib), PCD.DELAYDIRECT, 35, ...callSpecial(SPECIAL.Thing_Raise, [TID.zombie, 0]), PCD.DELAYDIRECT, 70, ...gib(TID.zombie), PCD.DELAYDIRECT, 35];
  return [...kills, ...checksScript(CHECKS, READ, { at: at + kills.length })];
}

export function buildDehDropPk3() {
  const behavior = acsScripts([{ code: killScript, open: false, number: 1 }], STRINGS);
  return pk3([
    { name: "maps/MAP01.wad", data: wad(mapLumps("MAP01", buildDehDropMap(), { behavior })) },
    { name: "dehacked.txt", data: DEHACKED },
    { name: "decorate.txt", data: DECORATE },
    { name: "cvarinfo.txt", data: `server int ${COUNTER_CVAR} = 0;\n` },
  ]);
}

async function runChecks(c, { waitTics = cap.waitTics, exec = (cc, text) => cap.exec(cc, text, { quietMs: 400 }) } = {}) {
  await waitTics(c, 10);
  await exec(c, "puke 1");
  await waitTics(c, 150);
  return judgeChecksCounter(CHECKS, counterValue(await exec(c, COUNTER_CVAR), COUNTER_CVAR));
}

const PASSED = "each patched death dropped its item once, and the DECORATE one at each call";

export async function judgeLaunch(c, inst, label, files = {}, deps = {}) {
  return result(label, await runChecks(c, deps), PASSED);
}

export async function judgeNetplay(set, label, deps = {}) {
  return result(label, (await runChecks(set.server.c, deps)).map((f) => `the server: ${f}`), PASSED);
}

export const SIDES = [{ name: "vk", launchCvars: { ...MUTE, sv_nomonsters: 0 } }];
export const CONFIGS = [{ name: "snap3", players: 1, observers: 1, serverCvars: { ...SNAP_SERVER_CVARS, fua_snap_nolegacy: 3 } }];

runScenarioIfMain(import.meta.url, () => ({ name: "mbfdehdrop", wad: buildDehDropPk3(), maps: ["MAP01"], sides: SIDES, configs: CONFIGS, judgeLaunch, judgeNetplay }),
  compareOfflineAndOnline);
