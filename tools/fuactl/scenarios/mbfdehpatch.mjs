// [Doruk-Aksoy] DeHackEd and MBF21 fixes ported from UZDoom: exit 0 when a patch's "MBF21 Bits = BOSS" keeps splash immunity, HIGHERMPROB leaves
// MISSILEEVENMORE alone, "Dropped item = 0" drops nothing, NailBomb fires its nails, RadiusDamage hurts what is in its radius, a patched missile gets its
// implicit flags, DeHackEd things slam back to idle, A_AddFlags COUNTITEM counts the item, and offline A_ConsumeAmmo takes a patched weapon's ammo, each
// read by ACS on the game's own side.
//
// usage:  node scenarios/mbfdehpatch.mjs
import { UdmfMap, wad, mapLumps, pk3 } from "../src/udmf.mjs";
import { acsScripts, callFunc, checksScript, counterValue, judgeChecksCounter, ACSF, PCD } from "../src/acs.mjs";
import { runScenarioIfMain, compareOfflineAndOnline, MUTE } from "../src/template.mjs";
import * as cap from "../src/capture.mjs";
import { addPlayerStarts, result } from "../src/netacs.mjs";
import { SNAP_SERVER_CVARS } from "../src/netplay.mjs";

export const COUNTER_CVAR = "zx_dehpatch";
export const STRINGS = [COUNTER_CVAR, "NORADIUSDMG", "BOSS", "MISSILEEVENMORE", "RETARGETAFTERSLAM", "NOTELEPORT", "ACTIVATEIMPACT", "ACTIVATEPCROSS", "Clip", "Shell", "HealthBonus", "HIGHERMPROB"];
const S = Object.fromEntries(STRINGS.map((s, i) => [s, i]));
export const TID = { zombie: 10, sergeant: 11, missile: 12, boss: 13, higher: 14, item: 15, target: 16, decoHigher: 17, blastTarget: 18, blaster: 19 };
const LEVELINFO_TOTAL_ITEMS = 5;
// [Doruk-Aksoy] ZDoom's TakeInventory and CheckInventory p-codes, which act on the activator (the puking player).
const TAKEINVENTORY = 145, CHECKINVENTORY = 147, APROP_HEALTH = 0, APROP_HEIGHT = 35, TARGET_HEALTH = 1000;
// [Doruk-Aksoy] The player's health before a health bonus under compat_dehhealth, at the patch's max health 150 already past it.
export const PLAYER_HEALTH = 200;
// [Doruk-Aksoy] The shells the player holds before firing, set exactly so no pickup amount (Freedoom's own patch) decides it.
export const SHELLS = 20;

// [Doruk-Aksoy] DeHackEd sizes are 16.16 fixed point.
const FIX = (units) => units * 65536;
// [Doruk-Aksoy] Things 151 to 154 are DEHEXTRA's, placed by the doomednums the patch gives them.
export const DEHACKED = [
  "Patch File for DeHackEd v3.0", "", "Doom version = 2021", "Patch format = 6", "",
  "Thing 2 (Zombieman)", "Dropped item = 0", "",
  "Thing 3 (Shotgun guy)", "Death frame = 1100", "Exploding frame = 1100", "",
  "Frame 1100", "Duration = 1", "Next frame = 1101", "",
  "Frame 1101", "Duration = -1", "Next frame = 1101", "",
  "Thing 151", "ID # = 20360", "Bits = MISSILE+NOGRAVITY", `Width = ${FIX(8)}`, `Height = ${FIX(8)}`, "",
  "Thing 152", "ID # = 20361", "Bits = SOLID", "MBF21 Bits = BOSS", "",
  "Thing 153", "ID # = 20362", "Bits = SOLID", "MBF21 Bits = HIGHERMPROB", `Physical height = ${FIX(40)}`, `Projectile pass height = ${FIX(64)}`, "",
  "Thing 154", "ID # = 20364", "Bits = SOLID+SHOOTABLE", `Hit points = ${TARGET_HEALTH}`, `Width = ${FIX(48)}`, `Height = ${FIX(56)}`, "",
  // [Doruk-Aksoy] A monster whose death is RadiusDamage(200, 192), which DEHACKED refused while A_RadiusDamage's parameters had no defaults.
  "Thing 155", "ID # = 20366", "Bits = SOLID+SHOOTABLE+COUNTKILL", "Hit points = 10", `Width = ${FIX(40)}`, `Height = ${FIX(56)}`, "Death frame = 1104", "",
  "Frame 1104", "Duration = 1", "Next frame = 1101", "Args1 = 200", "Args2 = 192", "",
  "Weapon 2 (Shotgun)", "Bobbing frame = 1103", "Shooting frame = 1102", "",
  "Frame 1102", "Duration = 7", "Next frame = 1103", "",
  "Frame 1103", "Duration = 1", "Next frame = 1103", "",
  "Misc 0", "Max Health = 150", "",
  "[CODEPTR]", "FRAME 1100 = NailBomb", "FRAME 1102 = ConsumeAmmo", "FRAME 1103 = WeaponReady", "FRAME 1104 = RadiusDamage", "",
].join("\n");

// [Doruk-Aksoy] A COUNTITEM the actor gives itself through MBF21's pointer, as the map's item total must count.
export const DECORATE = ["actor ZxItemFlag 20363", "{", "\t+NOGRAVITY", "\tStates", "\t{", "\tSpawn:", "\t\tTNT1 A 1", "\t\tTNT1 A -1 A_AddFlags(8388608)", "\t\tStop", "\t}", "}",
  // [Doruk-Aksoy] UZDoom's deprecated DECORATE flag, MinMissileChance 160, which reads back as set.
  "actor ZxHigherProb 20365", "{", "\t+NOGRAVITY", "\t+HIGHERMPROB", "\tStates", "\t{", "\tSpawn:", "\t\tTNT1 A -1", "\t\tStop", "\t}", "}", ""].join("\n");

// [Doruk-Aksoy] The words that leave each kind of value on the stack.
export const READ = {
  flag: ([tid, name]) => callFunc(ACSF.CheckFlag, [tid, S[name]]),
  count: (name) => [PCD.PUSHNUMBER, S[name], PCD.PUSHNUMBER, 0, PCD.THINGCOUNTNAME],
  hurt: (tid) => [PCD.PUSHNUMBER, tid, PCD.PUSHNUMBER, APROP_HEALTH, PCD.GETACTORPROPERTY, PCD.PUSHNUMBER, TARGET_HEALTH, PCD.LT],
  items: () => [PCD.PUSHNUMBER, LEVELINFO_TOTAL_ITEMS, PCD.GETLEVELINFO],
  prop: ([tid, prop]) => [PCD.PUSHNUMBER, tid, PCD.PUSHNUMBER, prop, PCD.GETACTORPROPERTY],
  shellsSpent: () => [PCD.PUSHNUMBER, S.Shell, CHECKINVENTORY, PCD.PUSHNUMBER, SHELLS, PCD.LT],
};

// [Doruk-Aksoy] What every side reads, after the two monsters were killed: [what, kind, arg, want].
export const CHECKS = [
  ["MBF21 Bits = BOSS keeps splash immunity", "flag", [TID.boss, "NORADIUSDMG"], 1],
  ["MBF21 Bits = BOSS sets BOSS", "flag", [TID.boss, "BOSS"], 1],
  ["HIGHERMPROB is not MISSILEEVENMORE", "flag", [TID.higher, "MISSILEEVENMORE"], 0],
  ["MBF21 Bits = HIGHERMPROB reads back as HIGHERMPROB", "flag", [TID.higher, "HIGHERMPROB"], 1],
  ["DECORATE +HIGHERMPROB reads back", "flag", [TID.decoHigher, "HIGHERMPROB"], 1],
  ["a DeHackEd thing slams back to idle", "flag", [TID.zombie, "RETARGETAFTERSLAM"], 1],
  ["a patched missile cannot teleport", "flag", [TID.missile, "NOTELEPORT"], 1],
  ["a patched missile hits impact lines", "flag", [TID.missile, "ACTIVATEIMPACT"], 1],
  ["a patched missile crosses projectile lines", "flag", [TID.missile, "ACTIVATEPCROSS"], 1],
  ["Dropped item = 0 drops no clip", "count", "Clip", 0],
  ["NailBomb's nails hit a target past its explosion", "hurt", TID.target, 1],
  ["DEHACKED RadiusDamage hurts a target in its radius", "hurt", TID.blastTarget, 1],
  ["A_AddFlags COUNTITEM counts the item", "items", null, 1],
  ["Physical height sets the height", "prop", [TID.higher, APROP_HEIGHT], FIX(40)],
];
// [Doruk-Aksoy] Offline only, where the puking player is the one who fired.
export const AMMO_CHECK = ["A_ConsumeAmmo takes the patched shotgun's shells", "shellsSpent", null, 1];
export const HEALTH_CHECK = ["a health bonus stops at the patch's max health under compat_dehhealth", "prop", [0, APROP_HEALTH], PLAYER_HEALTH];

export function buildDehPatchMap() {
  const m = new UdmfMap();
  m.room(0, 0, 1024, 1024, { heightfloor: 0, heightceiling: 256, texturefloor: "FLOOR4_8", textureceiling: "CEIL3_5", lightlevel: 192 }, () => ({ side: { texturemiddle: "STARTAN2" } }));
  m.thing({ x: 256, y: 768, angle: 90, type: 3004, id: TID.zombie, ambush: true });
  m.thing({ x: 768, y: 768, angle: 90, type: 9, id: TID.sergeant, ambush: true });
  // [Doruk-Aksoy] 256 units from the sergeant, out of its 128-unit explosion, so only a nail reaches it.
  m.thing({ x: 512, y: 768, angle: 90, type: 20364, id: TID.target });
  m.thing({ x: 512, y: 896, angle: 270, type: 20360, id: TID.missile, height: 64 });
  m.thing({ x: 384, y: 512, angle: 270, type: 20361, id: TID.boss });
  m.thing({ x: 640, y: 512, angle: 270, type: 20362, id: TID.higher });
  m.thing({ x: 512, y: 640, angle: 270, type: 20363, id: TID.item });
  m.thing({ x: 448, y: 640, angle: 270, type: 20365, id: TID.decoHigher });
  // [Doruk-Aksoy] 128 units apart, south of the sergeant where no nail lines up with the target; the player starts 256 units from the blast.
  m.thing({ x: 512, y: 384, angle: 90, type: 20366, id: TID.blaster });
  m.thing({ x: 512, y: 256, angle: 90, type: 20364, id: TID.blastTarget });
  m.thing({ x: 512, y: 128, angle: 90, type: 1 });
  addPlayerStarts(m, [[384, 128], [640, 128]]);
  return m;
}

// [Doruk-Aksoy] Script 3: the puking player's shells set to SHELLS, and its health to PLAYER_HEALTH before a health bonus.
export const SET_SHELLS = [PCD.PUSHNUMBER, S.Shell, PCD.PUSHNUMBER, 999, TAKEINVENTORY, PCD.PUSHNUMBER, S.Shell, PCD.PUSHNUMBER, SHELLS, PCD.GIVEINVENTORY,
  PCD.PUSHNUMBER, 0, PCD.PUSHNUMBER, APROP_HEALTH, PCD.PUSHNUMBER, PLAYER_HEALTH, PCD.SETACTORPROPERTY, PCD.PUSHNUMBER, S.HealthBonus, PCD.PUSHNUMBER, 1, PCD.GIVEINVENTORY, PCD.TERMINATE];

// [Doruk-Aksoy] compat_dehhealth, under which the health bonus stops at DeHackEd's max health.
export const MAPINFO = "map MAP01 \"MAP01\"\n{\n  compat_dehhealth = 1\n}\n";

export const checksFor = (offline) => (offline ? [...CHECKS, AMMO_CHECK, HEALTH_CHECK] : CHECKS);

export function buildDehPatchPk3() {
  const behavior = acsScripts([
    { code: checksScript(checksFor(true), READ), open: false, number: 1 },
    { code: (at) => checksScript(checksFor(false), READ, { at }), open: false, number: 2 },
    { code: SET_SHELLS, open: false, number: 3 },
  ], STRINGS);
  return pk3([
    { name: "maps/MAP01.wad", data: wad(mapLumps("MAP01", buildDehPatchMap(), { behavior })) },
    { name: "dehacked.txt", data: DEHACKED },
    { name: "decorate.txt", data: DECORATE },
    { name: "cvarinfo.txt", data: `server int ${COUNTER_CVAR} = 0;\n` },
    { name: "mapinfo.txt", data: MAPINFO },
  ]);
}

// [Doruk-Aksoy] Kills the two monsters (the sergeant's death fires the nail bomb), runs the checks a few tics on, and reads the counter.
async function killAndCheck(c, script, checks, deps) {
  const { waitTics = cap.waitTics, exec = (cc, text) => cap.exec(cc, text, { quietMs: 400 }) } = deps;
  await exec(c, "kill monsters");
  await waitTics(c, 3);
  await exec(c, `puke ${script}`);
  await waitTics(c, 5);
  return judgeChecksCounter(checks, counterValue(await exec(c, COUNTER_CVAR), COUNTER_CVAR));
}

export async function judgeLaunch(c, inst, label, files = {}, deps = {}) {
  const { waitTics = cap.waitTics, exec = (cc, text) => cap.exec(cc, text, { quietMs: 400 }) } = deps;
  await waitTics(c, 10);
  // [Doruk-Aksoy] The patched shotgun, raised, fired for two seconds.
  for (const cmd of ["god", "give shotgun", "use Shotgun", "puke 3"]) await exec(c, cmd);
  await waitTics(c, 35);
  await exec(c, "+attack");
  await waitTics(c, 70);
  await exec(c, "-attack");
  const faults = await killAndCheck(c, 1, checksFor(true), { waitTics, exec });
  return faults.length ? { line: `FAIL ${label}: ${faults.join("; ")}`, failed: 1 }
    : { line: `PASS ${label}: every DeHackEd and MBF21 check held, the patched shotgun's shells spent`, failed: 0 };
}

export async function judgeNetplay(set, label, deps = {}) {
  const { waitTics = cap.waitTics } = deps;
  await waitTics(set.server.c, 35);
  const faults = (await killAndCheck(set.server.c, 2, checksFor(false), deps)).map((f) => `the server: ${f}`);
  return result(label, faults, "every DeHackEd and MBF21 check held on the server");
}

export const SIDES = [{ name: "vk", launchCvars: { ...MUTE, sv_nomonsters: 0 } }];
export const CONFIGS = [{ name: "lan", players: 1, observers: 1 }, { name: "snap", players: 1, observers: 1, serverCvars: SNAP_SERVER_CVARS }];

runScenarioIfMain(import.meta.url, () => ({ name: "mbfdehpatch", wad: buildDehPatchPk3(), maps: ["MAP01"], sides: SIDES, configs: CONFIGS, judgeLaunch, judgeNetplay }),
  compareOfflineAndOnline);
