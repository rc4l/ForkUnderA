// [Doruk-Aksoy] UZDoom's MBF21_ DECORATE names, A_WeaponAlert and a must-exist DeHackEd lookup: exit 0 when MBF21_AddFlags, MBF21_RemoveFlags and
// MBF21_JumpIfFlagsSet set, clear and test a flag, MBF21_JumpIfHealthBelow jumps under its value only, MBF21_JumpIfTargetCloser jumps for the near
// monster only, A_WeaponAlert from the player wakes a listener hidden behind a pillar, a DSDHacked A_RandomJump to a frame no patch made does
// not jump, and a PWAD class of a DSDHacked thing's name takes its patch, offline and on a server. The build before knows none of the names,
// jumps into a blank frame, and patches a second class of the name.
//
// usage:  node scenarios/mbfdecnames.mjs
import { UdmfMap, wad, mapLumps, pk3 } from "../src/udmf.mjs";
import { acsScripts, checksScript, counterValue, judgeChecksCounter, PCD } from "../src/acs.mjs";
import { runScenarioIfMain, compareOfflineAndOnline, MUTE } from "../src/template.mjs";
import * as cap from "../src/capture.mjs";
import { addPlayerStarts, result } from "../src/netacs.mjs";
import { SNAP_SERVER_CVARS } from "../src/netplay.mjs";

export const COUNTER_CVAR = "zx_decnames";
export const STRINGS = [COUNTER_CVAR, "ZxFlagsSeen", "ZxFlagsBad", "ZxHealthSeen", "ZxHealthBad", "ZxNearSeen", "ZxHeard", "ZxAlertItem"];
const S = Object.fromEntries(STRINGS.map((s, i) => [s, i]));
export const TID = { jumper: 61, dsd: 62 };
// [Doruk-Aksoy] A PWAD's class of a DSDHacked thing's name: its mass is DECORATE's, its health and editor number the patch's.
export const DSD_CLASS = { name: "Deh_Actor_520", thing: 521, ednum: 20386, mass: 777, health: 55 };
const APROP_Health = 0, APROP_Mass = 32;
export const PLAYER = { x: 1216, y: 576 };
// [Doruk-Aksoy] The near monster 71 units along each axis from the player (100.4), the far one 100 (141.4), either side of 103.
export const NEAR_OFFSET = 71, FAR_OFFSET = 100, CLOSER_DISTANCE = 103;
// [Doruk-Aksoy] A listener facing away behind a solid pillar, out of the player's sight, which only a sound alert wakes.
export const LISTENER = { x: 256, y: 900 }, PILLAR = { x0: 320, y0: 800, x1: 384, y1: 1000 };
const NOGRAVITY = 512;	// [Doruk-Aksoy] MF_NOGRAVITY, a vanilla flag bit as MBF21's flag functions take them

const marker = (name) => ["actor " + name, "{", "\t+NOGRAVITY", "\tStates", "\t{", "\tSpawn:", "\t\tTNT1 A -1", "\t\tStop", "\t}", "}"];
const spawns = (name) => `\t\tTNT1 A 1 A_SpawnItemEx("${name}")`;
const monster = (name, ednum, see) => [`actor ${name} ${ednum}`, "{", "\tHealth 1000", "\tRadius 20", "\tHeight 56", "\tMonster", "\t+LOOKALLAROUND",
  "\tStates", "\t{", "\tSpawn:", "\t\tPOSS A 4 A_Look", "\t\tLoop", "\tSee:", ...see, "\t}", "}"];

export const DECORATE = [
  // [Doruk-Aksoy] Each Spawn opens on a frame without an action, as an actor spawning runs none of its first frame's.
  "actor ZxFlagger 20381", "{", "\tStates", "\t{", "\tSpawn:", "\t\tTNT1 A 1",
  `\t\tTNT1 A 1 MBF21_AddFlags(${NOGRAVITY}, 0)`, `\t\tTNT1 A 1 MBF21_JumpIfFlagsSet("Set", ${NOGRAVITY}, 0)`, "\t\tTNT1 A -1", "\t\tStop",
  "\tSet:", spawns("ZxFlagsSeen"), `\t\tTNT1 A 1 MBF21_RemoveFlags(${NOGRAVITY}, 0)`, `\t\tTNT1 A 1 MBF21_JumpIfFlagsSet("Bad", ${NOGRAVITY}, 0)`, "\t\tTNT1 A -1", "\t\tStop",
  "\tBad:", spawns("ZxFlagsBad"), "\t\tTNT1 A -1", "\t\tStop", "\t}", "}",
  "actor ZxHealthy 20382", "{", "\tHealth 100", "\tStates", "\t{", "\tSpawn:", "\t\tTNT1 A 1",
  '\t\tTNT1 A 1 MBF21_JumpIfHealthBelow("Bad", 100)', '\t\tTNT1 A 1 MBF21_JumpIfHealthBelow("Below", 101)', "\t\tTNT1 A -1", "\t\tStop",
  "\tBelow:", spawns("ZxHealthSeen"), "\t\tTNT1 A -1", "\t\tStop",
  "\tBad:", spawns("ZxHealthBad"), "\t\tTNT1 A -1", "\t\tStop", "\t}", "}",
  ...monster("ZxCloser", 20383, [`\t\tPOSS A 2 MBF21_JumpIfTargetCloser("Near", ${CLOSER_DISTANCE})`, "\t\tPOSS A -1", "\t\tStop",
    "\tNear:", '\t\tPOSS A 1 A_SpawnItemEx("ZxNearSeen")', "\t\tPOSS A -1", "\t\tStop"]),
  ...monster("ZxListener", 20384, ['\t\tPOSS A 1 A_SpawnItemEx("ZxHeard")', "\t\tPOSS A -1", "\t\tStop"]),
  // [Doruk-Aksoy] A_WeaponAlert is an Inventory function, run with the player as self from an item used as it is given.
  "actor ZxAlertItem : CustomInventory", "{", "\t+INVENTORY.AUTOACTIVATE", "\tStates", "\t{", "\tUse:", "\t\tTNT1 A 0 A_WeaponAlert", "\t\tStop", "\t}", "}",
  ...["ZxFlagsSeen", "ZxFlagsBad", "ZxHealthSeen", "ZxHealthBad", "ZxNearSeen", "ZxHeard"].flatMap(marker),
  // [Doruk-Aksoy] Named as DSDHacked's Thing 521, so the patch below must take this class, not make a second of the name.
  `actor ${DSD_CLASS.name}`, "{", `\tMass ${DSD_CLASS.mass}`, "\tStates", "\t{", "\tSpawn:", "\t\tTNT1 A -1", "\t\tStop", "\t}", "}",
  ""].join("\n");

// [Doruk-Aksoy] A DEHEXTRA thing whose first frame, past the pools, RandomJumps for sure (misc2 256) to frame 20500, which no patch makes, then ends in frame 0.
export const DEHACKED = [
  "Patch File for DeHackEd v3.0", "", "Doom version = 2021", "Patch format = 6", "",
  "Thing 158", "ID # = 20385", "Initial frame = 20100", "",
  "Frame 20100", "Duration = 1", "Next frame = 20101", "Unknown 1 = 20500", "Unknown 2 = 256", "",
  "Frame 20101", "Duration = 1", "Next frame = 0", "",
  `Thing ${DSD_CLASS.thing}`, `ID # = ${DSD_CLASS.ednum}`, `Hit points = ${DSD_CLASS.health}`, "",
  "[CODEPTR]", "FRAME 20100 = RandomJump", "",
].join("\n");

export const READ = {
  tidcount: (tid) => [PCD.PUSHNUMBER, 0, PCD.PUSHNUMBER, tid, PCD.THINGCOUNT],
  classcount: (name) => [PCD.PUSHNUMBER, S[name], PCD.PUSHNUMBER, 0, PCD.THINGCOUNTNAME],
  prop: ([tid, p]) => [PCD.PUSHNUMBER, tid, PCD.PUSHNUMBER, p, PCD.GETACTORPROPERTY],
};
export const CHECKS = [
  ["MBF21_AddFlags sets a flag MBF21_JumpIfFlagsSet finds", "classcount", "ZxFlagsSeen", 1],
  ["MBF21_RemoveFlags clears it", "classcount", "ZxFlagsBad", 0],
  ["MBF21_JumpIfHealthBelow jumps under its value", "classcount", "ZxHealthSeen", 1],
  ["MBF21_JumpIfHealthBelow does not jump at its value", "classcount", "ZxHealthBad", 0],
  ["MBF21_JumpIfTargetCloser jumps for the near monster only", "classcount", "ZxNearSeen", 1],
  ["A_WeaponAlert wakes a listener out of sight", "classcount", "ZxHeard", 1],
  ["a DSDHacked A_RandomJump to a frame no patch made does not jump", "tidcount", TID.jumper, 0],
  ["a DSDHacked thing named as a PWAD's class keeps that class's mass", "prop", [TID.dsd, APROP_Mass], DSD_CLASS.mass],
  ["and takes the patch's health", "prop", [TID.dsd, APROP_Health], DSD_CLASS.health],
];

// [Doruk-Aksoy] Script 2, puked once the side's notarget is off: the alert item goes to the activator, or with the server's world activator to every player.
export const ALERT_SCRIPT_NUMBER = 2;
export const ALERT_SCRIPT = [PCD.PUSHNUMBER, S.ZxAlertItem, PCD.PUSHNUMBER, 1, PCD.GIVEINVENTORY, PCD.TERMINATE];

export function buildDecNamesMap() {
  const m = new UdmfMap();
  const room = m.room(0, 0, 1536, 1024, { heightfloor: 0, heightceiling: 256, texturefloor: "FLOOR4_8", textureceiling: "CEIL3_5", lightlevel: 192 },
    () => ({ side: { texturemiddle: "STARTAN2" } }));
  m.block(PILLAR.x0, PILLAR.y0, PILLAR.x1, PILLAR.y1, { heightfloor: 0, heightceiling: 0, texturefloor: "FLOOR4_8", textureceiling: "CEIL3_5", lightlevel: 192 },
    room, () => ({ texturetop: "STARTAN2", texturebottom: "STARTAN2" }));
  m.thing({ x: PLAYER.x, y: PLAYER.y, angle: 180, type: 1 });
  addPlayerStarts(m, [[PLAYER.x, PLAYER.y + 96], [PLAYER.x, PLAYER.y - 96]]);
  m.thing({ x: 512, y: 192, angle: 0, type: 20381 });
  m.thing({ x: 640, y: 192, angle: 0, type: 20382 });
  m.thing({ x: PLAYER.x - NEAR_OFFSET, y: PLAYER.y - NEAR_OFFSET, angle: 45, type: 20383 });
  m.thing({ x: PLAYER.x - FAR_OFFSET, y: PLAYER.y + FAR_OFFSET, angle: 315, type: 20383 });
  m.thing({ x: LISTENER.x, y: LISTENER.y, angle: 180, type: 20384 });
  m.thing({ x: 768, y: 192, angle: 0, type: 20385, id: TID.jumper });
  m.thing({ x: 896, y: 192, angle: 0, type: DSD_CLASS.ednum, id: TID.dsd });
  return m;
}

export function buildDecNamesPk3() {
  const scripts = [{ code: checksScript(CHECKS, READ), open: false, number: 1 }, { code: ALERT_SCRIPT, open: false, number: ALERT_SCRIPT_NUMBER }];
  return pk3([
    { name: "maps/MAP01.wad", data: wad(mapLumps("MAP01", buildDecNamesMap(), { behavior: acsScripts(scripts, STRINGS) })) },
    { name: "decorate.txt", data: DECORATE },
    { name: "dehacked.txt", data: DEHACKED },
    { name: "cvarinfo.txt", data: `server int ${COUNTER_CVAR} = 0;\n` },
  ]);
}

// [Doruk-Aksoy] Alerts only now, since the launch hands over past tic 60 with notarget on until the side's toggle, then waits it out and pukes the checks.
async function runChecks(c, deps) {
  const { waitTics = cap.waitTics, exec = (cc, text) => cap.exec(cc, text, { quietMs: 400 }) } = deps;
  await exec(c, `puke ${ALERT_SCRIPT_NUMBER}`);
  await waitTics(c, 70);
  await exec(c, "puke 1");
  await waitTics(c, 3);
  return judgeChecksCounter(CHECKS, counterValue(await exec(c, COUNTER_CVAR), COUNTER_CVAR));
}

export async function judgeLaunch(c, inst, label, files = {}, deps = {}) {
  const faults = await runChecks(c, deps);
  return faults.length ? { line: `FAIL ${label}: ${faults.join("; ")}`, failed: 1 }
    : { line: `PASS ${label}: the MBF21_ names, A_WeaponAlert and the must-exist jump behave as UZDoom's`, failed: 0 };
}

export async function judgeNetplay(set, label, deps = {}) {
  const faults = (await runChecks(set.server.c, deps)).map((f) => `the server: ${f}`);
  return result(label, faults, "the server's MBF21_ names, A_WeaponAlert and the must-exist jump behave as UZDoom's");
}

// [Doruk-Aksoy] Notarget toggled back off (the launch turns it on), since a notarget player is never seen or heard.
export const SIDES = [{ name: "vk", launchCvars: { ...MUTE, sv_nomonsters: 0 }, commands: ["notarget"] }];
export const CONFIGS = [{ name: "lan", players: 1, observers: 1 }, { name: "snap", players: 1, observers: 1, serverCvars: SNAP_SERVER_CVARS }];

runScenarioIfMain(import.meta.url, () => ({ name: "mbfdecnames", wad: buildDecNamesPk3(), maps: ["MAP01"], sides: SIDES, configs: CONFIGS, judgeLaunch, judgeNetplay }),
  compareOfflineAndOnline);
