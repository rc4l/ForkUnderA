// [Doruk-Aksoy] The older ACS functions and p-codes at UZDoom's answers (.claude/notes/acs-older-parity.md): exit 0 when script 1 logs UZDoom's value for every check,
// [Doruk-Aksoy] script 3's sector damage with DAMAGE_NO_ARMOR leaves the player's armour whole, script 4's inventory and script 5's non-actor classes answer as UZDoom's;
// [Doruk-Aksoy] the map's MAPINFO turns on compat_scriptwait and compat_noacsargcheck, and both engines run with sv_nomonsters 1.
//
// usage:  node scenarios/acsolder.mjs              ours, against the answers below
//         node scenarios/acsolder.mjs --uzdoom     UZDoom (FUACTL_UZDOOM), against the same answers
import { UdmfMap, wad, mapLumps, pk3 } from "../src/udmf.mjs";
import { acsScripts, ACSF, PCD, SCRIPT, callFunc } from "../src/acs.mjs";
import { SPECIAL, THING } from "../src/doomnums.mjs";
import { runScenarioIfMain, compareEachLaunch } from "../src/template.mjs";
import * as cap from "../src/capture.mjs";
import fs from "node:fs";
import os from "node:os";
import path from "node:path";
import { fileURLToPath } from "node:url";
import { runUzdoom } from "../src/uzdoom.mjs";

// [Doruk-Aksoy] P-codes and functions fuactl's tables leave out, numbered as p_acs.h and EACSFunctions.
const P = { SCRIPTWAITDIRECT: 82, PRINTNAME: 131, FIXEDDIV: 137, CLEARINVENTORY: 142, CHECKINVENTORY: 147, SPAWN: 149, SIN: 220, COS: 221, VECTORANGLE: 222,
  GETLINEROWOFFSET: 258, PLAYERHEALTH: 120, SECTORDAMAGE: 328, DIVIDE: 17 };
const F = { Warp: 92, SetActivator: 12, SpawnSpotFacingForced: 21, GetUserVariable: 25, GetPolyobjX: 33, GetPolyobjY: 34, DropItem: 74, SetLineActivation: 76, GetArmorInfo: 81, GetActorRoll: 90 };
const LS = { ACS_Execute: 80, ThrustThing: 72, Thing_ChangeTID: 176 };
const SPAC_Cross = 1, PLAYERINFO_NEVERSWITCH = 4, DAMAGE_PLAYERS = 1, DAMAGE_NO_ARMOR = 16, ARMORINFO_ACTUALSAVEAMOUNT = 5;
const APROP_Damage = 2, APROP_SpawnHealth = 17, PRINTNAME_LEVEL = -2, PRINTNAME_NEXTLEVEL = -4, PRINTNAME_NEXTSECRET = -5;
const WARPF_TOFLOOR = 0x100, WARPF_ABSOLUTEPOSITION = 0x400, APROP_Health = 0, WARPEE_TID = 50, WARP_SPOT = 51;
const ROOM_TAG = 5, REPEAT_LINE = 30, ONCE_LINE = 31, ROLL_TID = 20, MOVED_TID = 22, DAMAGE_TID = 40, FACING_SPOT = 41, FACED_TID = 42;

export const STRINGS = ["older", " ", "DoomImp", "GreenArmor", "BasicArmor", "Fire", "", "dmg", "Clip", "ZxDamageExpr", "health", "pn", "ZxKeep", "armor", "inv", "Thinker", "na", "ZxWarpee", "warp", "Jumped"];
const S = Object.fromEntries(STRINGS.map((s, i) => [s, i]));

const fixed = (v) => Math.round(v * 65536);
const push = (...vals) => vals.flatMap((v) => [PCD.PUSHNUMBER, v]);
const spec = (special, ...args) => [...push(...args), PCD.LSPEC1 + args.length - 1, special];
const printString = (i) => [...push(i), PCD.PRINTSTRING];
const spawn = (cls, x, y) => [...push(cls, fixed(x), fixed(y), 0, 0, 0), P.SPAWN];

// [Doruk-Aksoy] Each check pushes one value, in order, with UZDoom's answer.
export const CHECKS = [
  // [Doruk-Aksoy] 32767 / 0.5 overflows 32 bits, which UZDoom clamps and a 48.16 quotient cut to 32 bits made negative.
  { what: "FixedDiv(32767.0, 0.5)", words: [...push(fixed(32767), fixed(0.5)), P.FIXEDDIV], want: 2147483647 },
  { what: "FixedDiv(1.0, 0)", words: [...push(fixed(1), 0), P.FIXEDDIV], want: 2147483647 },
  { what: "FixedDiv(-1.0, 0)", words: [...push(fixed(-1), 0), P.FIXEDDIV], want: -2147483648 },
  { what: "FixedDiv(-3.0, 2.0)", words: [...push(fixed(-3), fixed(2)), P.FIXEDDIV], want: fixed(-1.5) },
  // [Doruk-Aksoy] The fine sine table answered 25 for the smallest angle, its first entry.
  { what: "Sin(1)", words: [...push(1), P.SIN], want: 6 },
  { what: "Sin(-1)", words: [...push(-1), P.SIN], want: -6 },
  { what: "Sin(0.25)", words: [...push(16384), P.SIN], want: 65536 },
  { what: "Cos(0.125)", words: [...push(8192), P.COS], want: 46341 },
  { what: "VectorAngle(1000, -1)", words: [...push(1000, -1), P.VECTORANGLE], want: 65525 },
  { what: "VectorAngle(-1.0, 0)", words: [...push(fixed(-1), 0), P.VECTORANGLE], want: 32768 },
  // [Doruk-Aksoy] A missing polyobject is 32-bit FIXED_MAX, where 48.16 FIXED_MAX cut to 32 bits gave -1.
  { what: "GetPolyobjX(missing)", words: callFunc(F.GetPolyobjX, [99]), want: 2147483647 },
  { what: "GetPolyobjY(missing)", words: callFunc(F.GetPolyobjY, [99]), want: 2147483647 },
  // [Doruk-Aksoy] UZDoom's never-switch is yes or no; our default switchonpickup 1 (switch to better) is no.
  { what: "GetPlayerInfo(NEVERSWITCH)", words: [...push(0, PLAYERINFO_NEVERSWITCH), PCD.GETPLAYERINFO], want: 0 },
  { what: "crossings of the line SetLineActivation made repeatable", words: [PCD.PUSHMAPVAR, 1], want: 2 },
  { what: "crossings of the line SetLineActivation made one-shot", words: [PCD.PUSHMAPVAR, 2], want: 1 },
  // [Doruk-Aksoy] The crossed line's front mid offset is -1.5, which UZDoom's int() makes -1 and a shift made -2.
  { what: "GetLineRowOffset(-1.5)", words: [PCD.PUSHMAPVAR, 3], want: -1 },
  // [Doruk-Aksoy] compat_scriptwait goes on at once past a script not yet started, where the normal wait sees it start and end (2).
  { what: "ScriptWait under compat_scriptwait", words: [PCD.PUSHMAPVAR, 5], want: 0 },
  { what: "GetActorRoll(second actor SetActorRoll turned)", words: callFunc(F.GetActorRoll, [ROLL_TID]), want: 8192 },
  // [Doruk-Aksoy] compat_noacsargcheck lets CheckClass read the class its caller left under the stack top, as UZDoom does.
  { what: "CheckClass with no arguments under compat_noacsargcheck", words: [...push(S.DoomImp), PCD.DROP, PCD.CALLFUNC, 0, ACSF.CheckClass], want: 1 },
  // [Doruk-Aksoy] Under sv_nomonsters UZDoom spawns no monster from a script, items still.
  { what: "Spawn(DoomImp) under sv_nomonsters", words: spawn(S.DoomImp, 384, 448), want: 0 },
  { what: "Spawn(Clip) under sv_nomonsters", words: spawn(S.Clip, 384, 448), want: 1 },
  // [Doruk-Aksoy] The spot faces 10 degrees, 1820 ACS units exactly, which a byte angle rounded to 1792.
  { what: "GetActorAngle(spawned facing a 10-degree spot)", words: [PCD.PUSHMAPVAR, 6], want: 1820 },
  // [Doruk-Aksoy] A player class whose MaxHealth is unset answers Dehacked's 100, as UZDoom's GetMaxHealth.
  { what: "APROP_SpawnHealth(player)", words: [PCD.PUSHMAPVAR, 7], want: 100 },
  // [Doruk-Aksoy] A damage expression evaluated, where the raw field held its tagged index.
  { what: "APROP_Damage(Damage (7))", words: [...push(DAMAGE_TID, APROP_Damage), PCD.GETACTORPROPERTY], want: 7 },
  { what: "GetUserVariable(player, health)", words: [PCD.PUSHMAPVAR, 8], want: 100 },
];

// [Doruk-Aksoy] Script 1: sets both lines' activation, thrusts the player north across both and back, waits on script 7 through scripts 8's start, spawns at the facing
// [Doruk-Aksoy] spot and the damage actor, turns both rolled barrels, then logs every check and, on its own line, the level's, next and secret maps' names.
export function buildScript() {
  return [
    ...callFunc(F.SetLineActivation, [REPEAT_LINE, SPAC_Cross, 1]), PCD.DROP,
    ...callFunc(F.SetLineActivation, [ONCE_LINE, SPAC_Cross, 0]), PCD.DROP,
    ...spec(LS.ThrustThing, 64, 30, 1, 0), PCD.DELAYDIRECT, 70,
    ...spec(LS.ThrustThing, 192, 30, 1, 0), PCD.DELAYDIRECT, 70,
    ...spec(LS.ACS_Execute, 8, 0), P.SCRIPTWAITDIRECT, 7, PCD.PUSHMAPVAR, 4, PCD.ASSIGNMAPVAR, 5,
    ...callFunc(F.SpawnSpotFacingForced, [S.Clip, FACING_SPOT, FACED_TID]), PCD.DROP, ...push(FACED_TID), PCD.GETACTORANGLE, PCD.ASSIGNMAPVAR, 6,
    ...callFunc(ACSF.SpawnForced, [S.ZxDamageExpr, fixed(448), fixed(448), 0, DAMAGE_TID, 0]), PCD.DROP,
    // [Doruk-Aksoy] The player's values are read while it is still the activator.
    ...push(0, APROP_SpawnHealth), PCD.GETACTORPROPERTY, PCD.ASSIGNMAPVAR, 7, ...callFunc(F.GetUserVariable, [0, S.health]), PCD.ASSIGNMAPVAR, 8,
    ...callFunc(ACSF.SetActorRoll, [ROLL_TID, 8192]), PCD.DROP,
    // [Doruk-Aksoy] The first barrel takes another tid, so GetActorRoll reads the second.
    ...callFunc(F.SetActivator, [ROLL_TID]), PCD.DROP, ...spec(LS.Thing_ChangeTID, 0, MOVED_TID),
    PCD.BEGINPRINT, ...printString(S.older),
    ...CHECKS.flatMap((c) => [...printString(S[" "]), ...c.words, PCD.PRINTNUMBER]),
    PCD.ENDLOG,
    PCD.BEGINPRINT, ...printString(S.pn), ...[PRINTNAME_LEVEL, PRINTNAME_NEXTLEVEL, PRINTNAME_NEXTSECRET].flatMap((n) => [...printString(S[" "]), ...push(n), P.PRINTNAME]),
    PCD.ENDLOG, PCD.TERMINATE];
}

// [Doruk-Aksoy] Script 3: green armour, then 10 sector damage with DAMAGE_NO_ARMOR, then the player's health and armour.
export function buildDamageScript() {
  return [...push(S.GreenArmor, 1), PCD.GIVEINVENTORY,
    ...push(ROOM_TAG, 10, S.Fire, S[""], DAMAGE_PLAYERS | DAMAGE_NO_ARMOR), P.SECTORDAMAGE,
    PCD.BEGINPRINT, ...printString(S.dmg), ...printString(S[" "]), P.PLAYERHEALTH, PCD.PRINTNUMBER,
    ...printString(S[" "]), ...push(S.BasicArmor), P.CHECKINVENTORY, PCD.PRINTNUMBER, PCD.ENDLOG, PCD.TERMINATE];
}

// [Doruk-Aksoy] Script 4: an unclearable item through ClearInventory, then green armour less 40 taken as lowercase "armor", and the armour's actual save amount.
export function buildInventoryScript() {
  return [...push(S.ZxKeep, 2), PCD.GIVEINVENTORY, P.CLEARINVENTORY,
    ...push(S.GreenArmor, 1), PCD.GIVEINVENTORY, ...push(S.armor, 40), PCD.TAKEINVENTORY,
    PCD.BEGINPRINT, ...printString(S.inv),
    ...printString(S[" "]), ...push(S.ZxKeep), P.CHECKINVENTORY, PCD.PRINTNUMBER,
    ...printString(S[" "]), ...push(S.BasicArmor), P.CHECKINVENTORY, PCD.PRINTNUMBER,
    ...printString(S[" "]), ...callFunc(F.GetArmorInfo, [ARMORINFO_ACTUALSAVEAMOUNT]), PCD.PRINTNUMBER, PCD.ENDLOG, PCD.TERMINATE];
}

// [Doruk-Aksoy] Script 10: the warpee warps beside the spot (east-facing, at 300,400) relative and turned a quarter, onto the raised floor's absolute spot, two radii ahead
// [Doruk-Aksoy] and half its height up (arguments 8 and 9), and into its Jumped state named without an exact flag; each warp's result and where it ended are logged.
export function buildWarpScript() {
  const units = (get) => [...push(WARPEE_TID), get, ...push(65536), P.DIVIDE];
  const where = [PCD.GETACTORX, PCD.GETACTORY, PCD.GETACTORZ].flatMap((get) => [...printString(S[" "]), ...units(get), PCD.PRINTNUMBER]);
  const result = (args) => [...printString(S[" "]), ...callFunc(F.Warp, args), PCD.PRINTNUMBER];
  return [...callFunc(ACSF.SpawnForced, [S.ZxWarpee, fixed(400), fixed(300), 0, WARPEE_TID, 0]), PCD.DROP,
    ...callFunc(F.SetActivator, [WARPEE_TID]), PCD.DROP,
    PCD.BEGINPRINT, ...printString(S.warp),
    ...result([WARP_SPOT, fixed(64), fixed(16), fixed(8), 16384, 0]), ...where, ...printString(S[" "]), ...push(WARPEE_TID), PCD.GETACTORANGLE, PCD.PRINTNUMBER,
    ...result([WARP_SPOT, fixed(440), fixed(400), fixed(4), 0, WARPF_ABSOLUTEPOSITION | WARPF_TOFLOOR]), ...printString(S[" "]), ...units(PCD.GETACTORZ), PCD.PRINTNUMBER,
    ...result([WARP_SPOT, 0, 0, 0, 0, 0, S.na, 0, fixed(0.5), fixed(2)]), ...where,
    ...result([WARP_SPOT, 0, 0, 0, 0, 0, S.Jumped]), ...printString(S[" "]), ...push(WARPEE_TID, APROP_Health), PCD.GETACTORPROPERTY, PCD.PRINTNUMBER,
    PCD.ENDLOG, PCD.TERMINATE];
}

// [Doruk-Aksoy] Script 5: Spawn and DropItem given a class that is no actor's, which stopped the old build with an error.
export function buildNonActorScript() {
  return [PCD.BEGINPRINT, ...printString(S.na), ...printString(S[" "]), ...spawn(S.Thinker, 384, 448), PCD.PRINTNUMBER,
    ...printString(S[" "]), ...callFunc(F.DropItem, [0, S.Thinker]), PCD.PRINTNUMBER, PCD.ENDLOG, PCD.TERMINATE];
}

const ROOM = { heightfloor: 0, heightceiling: 256, texturefloor: "FLOOR4_8", textureceiling: "CEIL3_5", lightlevel: 192, id: ROOM_TAG };
export const MAPINFO = 'map MAP01 "acsolder"\n{\n\tnext = "map02"\n\tsecretnext = "map03"\n\tcompat_scriptwait = 1\n\tcompat_noacsargcheck = 1\n}\n';
export const DECORATE = "Actor ZxKeep : Inventory\n{\n\tInventory.MaxAmount 5\n\t+INVENTORY.UNCLEARABLE\n}\n" +
  "Actor ZxDamageExpr\n{\n\tDamage (7)\n\tStates\n\t{\n\tSpawn:\n\t\tTNT1 A -1\n\t\tStop\n\t}\n}\n" +
  "Actor ZxWarpee\n{\n\tRadius 8\n\tHeight 16\n\tHealth 50\n\t+NOGRAVITY\n\tStates\n\t{\n\tSpawn:\n\t\tTNT1 A -1\n\t\tStop\n\tJumped:\n\t\tTNT1 A -1 A_SetHealth(77)\n\t\tStop\n\t}\n}\n";

export function buildPk3() {
  const m = new UdmfMap();
  const room = m.room(0, 0, 512, 512, ROOM, () => ({ side: { texturemiddle: "STARTAN2" } }));
  // [Doruk-Aksoy] Two strips the player crosses going north and coming back, each line's activation set by script 1: one starts one-shot, one starts repeatable.
  m.block(160, 200, 352, 240, ROOM, room, () => ({}), (edge) => (edge === "south" ? { offsety_mid: -1.5 } : {}),
    (edge) => (edge === "south" ? { id: REPEAT_LINE, special: SPECIAL.ACS_ExecuteAlways, arg0: 5, playeruse: true } : {}));
  m.block(160, 300, 352, 340, ROOM, room, () => ({}), () => ({}),
    (edge) => (edge === "south" ? { id: ONCE_LINE, special: SPECIAL.ACS_ExecuteAlways, arg0: 6, playeruse: true, repeatspecial: true } : {}));
  m.thing({ x: 256, y: 64, angle: 90, type: 1 });
  m.thing({ x: 64, y: 448, angle: 0, type: THING.ExplosiveBarrel, id: ROLL_TID });
  m.thing({ x: 112, y: 448, angle: 0, type: THING.ExplosiveBarrel, id: ROLL_TID });
  m.thing({ x: 448, y: 64, angle: 10, type: THING.MapSpot, id: FACING_SPOT });
  // [Doruk-Aksoy] The spot Warp measures from, facing east, and a floor raised to 32 that an absolute warp to the floor lands on.
  m.thing({ x: 300, y: 400, angle: 0, type: THING.MapSpot, id: WARP_SPOT });
  m.block(400, 360, 480, 440, { ...ROOM, heightfloor: 32 }, room);
  const scripts = [
    { code: buildScript(), type: SCRIPT.CLOSED, number: 1 },
    { code: buildDamageScript(), type: SCRIPT.CLOSED, number: 3 },
    { code: buildInventoryScript(), type: SCRIPT.CLOSED, number: 4 },
    { code: buildNonActorScript(), type: SCRIPT.CLOSED, number: 9 },
    { code: buildWarpScript(), type: SCRIPT.CLOSED, number: 10 },
    { code: [PCD.INCMAPVAR, 1, P.GETLINEROWOFFSET, PCD.ASSIGNMAPVAR, 3, PCD.TERMINATE], type: SCRIPT.CLOSED, number: 5 },
    { code: [PCD.INCMAPVAR, 2, PCD.TERMINATE], type: SCRIPT.CLOSED, number: 6 },
    { code: [...push(1), PCD.ASSIGNMAPVAR, 4, PCD.DELAYDIRECT, 5, ...push(2), PCD.ASSIGNMAPVAR, 4, PCD.TERMINATE], type: SCRIPT.CLOSED, number: 7 },
    { code: [PCD.DELAYDIRECT, 10, ...spec(LS.ACS_Execute, 7, 0), PCD.TERMINATE], type: SCRIPT.CLOSED, number: 8 },
  ];
  return pk3([{ name: "maps/MAP01.wad", data: wad(mapLumps("MAP01", m, { behavior: acsScripts(scripts, STRINGS) })) },
    { name: "mapinfo.txt", data: Buffer.from(MAPINFO, "latin1") }, { name: "decorate.txt", data: Buffer.from(DECORATE, "latin1") }]);
}

// [Doruk-Aksoy] What is wrong with the log against each check's answer and scripts 3, 4 and 9's lines.
export function judgeLog(log) {
  const text = String(log);
  const line = /older((?: -?\d+)+)/.exec(text);
  if (!line) return [`script 1 logged no checks (${text.trim().slice(0, 160)})`];
  const got = line[1].trim().split(" ").map(Number);
  if (got.length !== CHECKS.length) return [`script 1 logged ${got.length} values, not ${CHECKS.length}`];
  const faults = CHECKS.flatMap((c, i) => (got[i] === c.want ? [] : [`${c.what} is ${got[i]}, not ${c.want}`]));
  // [Doruk-Aksoy] UZDoom upper-cases map names, the next and secret maps among them, which printed a space before.
  const pn = /pn (.*)/.exec(text);
  if (!pn || pn[1].trim() !== "MAP01 MAP02 MAP03") faults.push(`PrintName logged "${pn ? pn[1].trim() : ""}", not "MAP01 MAP02 MAP03"`);
  const expect = (re, want, what) => {
    const m = re.exec(text);
    if (!m) faults.push(`${what} logged nothing`);
    else if (m.slice(1).join(" ") !== want) faults.push(`${what} logged ${m.slice(1).join(" ")}, not ${want}`);
  };
  // [Doruk-Aksoy] Without DAMAGE_NO_ARMOR green armour takes a third: 93 health and 97 armour.
  expect(/dmg (-?\d+) (-?\d+)/, "90 100", "sector damage with DAMAGE_NO_ARMOR (health, armour)");
  // [Doruk-Aksoy] The unclearable item stays, lowercase "armor" takes from the basic armour, and the actual save amount is the green armour's.
  expect(/inv (-?\d+) (-?\d+) (-?\d+)/, "2 60 100", "script 4 (unclearable item, armour after taking 40, actual save amount)");
  expect(/na (-?\d+) (-?\d+)/, "0 0", "script 9 (Spawn and DropItem of a non-actor class)");
  // [Doruk-Aksoy] The quarter turn is an ACS angle (taken raw before, about none) that turns the offset too, the raised floor is read under the new spot (the old floor
  // [Doruk-Aksoy] before), arguments 8 and 9 move it two of the spot's 20-unit radii ahead and half its 16 height up, and a state named without an exact flag is entered.
  expect(/warp((?: -?\d+){13})/, " 1 316 464 8 16384 1 36 1 340 400 8 1 77", "script 10 (Warp: result, x, y, z, angle; result, z on the raised floor; result, x, y, z with offsets; result, health after the state)");
  return faults;
}

export async function judgeLaunch(c, inst, label) {
  await cap.waitTics(c, 10);
  const heard = cap.listen(c);
  await cap.exec(c, "puke 1", { quietMs: 100 });
  await cap.waitTics(c, 200);
  // [Doruk-Aksoy] The sandbox makes the player a god, which no sector can hurt.
  for (let i = 0; i < 2 && !/(God|Degreelessness) mode off/i.test(await cap.exec(c, "god", { quietMs: 200 })); i++);
  for (const n of [3, 4, 9, 10]) await cap.exec(c, `puke ${n}`, { quietMs: 300 });
  heard.off();
  const faults = judgeLog(heard.text());
  return { line: faults.length ? `FAIL ${label}: ${faults.join("; ")}` : `PASS ${label}: ${CHECKS.length} older functions and p-codes, PrintName, DAMAGE_NO_ARMOR, the inventory, Warp and non-actor classes answer as UZDoom's`, failed: faults.length ? 1 : 0 };
}

// [Doruk-Aksoy] Offline launches already run with sv_nomonsters 1, which the Spawn checks need.
export const SIDES = [{ name: "vk" }];
export const UZDOOM_CHAIN = "wait 35;puke 1;wait 210;puke 3;wait 35;puke 4;wait 35;puke 9;wait 35;puke 10;wait 35;quit";

if (process.argv.includes("--uzdoom") && process.argv[1] && path.resolve(process.argv[1]) === fileURLToPath(import.meta.url)) {
  const dir = fs.mkdtempSync(path.join(os.tmpdir(), "acsolder-uzdoom-"));
  const pk3File = path.join(dir, "acsolder.pk3");
  fs.writeFileSync(pk3File, buildPk3());
  const faults = judgeLog(runUzdoom({ pk3: pk3File, map: "MAP01", chain: UZDOOM_CHAIN, dir, extra: ["+sv_nomonsters", "1"] }));
  console.log(faults.length ? `FAIL UZDoom: ${faults.join("; ")}` : `PASS UZDoom: ${CHECKS.length} checks and scripts 3, 4, 9 and 10 give these answers (${dir})`);
  process.exit(faults.length ? 1 : 0);
} else {
  runScenarioIfMain(import.meta.url, () => ({ name: "acsolder", wad: buildPk3(), maps: ["MAP01"], sides: SIDES, judgeLaunch }), compareEachLaunch);
}
