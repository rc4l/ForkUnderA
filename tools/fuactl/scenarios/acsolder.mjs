// [Doruk-Aksoy] The older ACS functions and p-codes at UZDoom's answers (.claude/notes/acs-older-parity.md): exit 0 when script 1 logs UZDoom's value for every check and
// [Doruk-Aksoy] script 3's sector damage with DAMAGE_NO_ARMOR leaves the player's armour whole; the map's MAPINFO turns on compat_scriptwait and compat_noacsargcheck.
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
const P = { SCRIPTWAITDIRECT: 82, FIXEDDIV: 137, CHECKINVENTORY: 147, SIN: 220, COS: 221, VECTORANGLE: 222, GETLINEROWOFFSET: 258, PLAYERHEALTH: 120, SECTORDAMAGE: 328 };
const F = { SetActivator: 12, GetPolyobjX: 33, GetPolyobjY: 34, SetLineActivation: 76, GetActorRoll: 90 };
const LS = { ACS_Execute: 80, ThrustThing: 72, Thing_ChangeTID: 176 };
const SPAC_Cross = 1, PLAYERINFO_NEVERSWITCH = 4, DAMAGE_PLAYERS = 1, DAMAGE_NO_ARMOR = 16;
const ROOM_TAG = 5, REPEAT_LINE = 30, ONCE_LINE = 31, ROLL_TID = 20, MOVED_TID = 22;

export const STRINGS = ["older", " ", "DoomImp", "GreenArmor", "BasicArmor", "Fire", "", "dmg"];
const S = Object.fromEntries(STRINGS.map((s, i) => [s, i]));

const fixed = (v) => Math.round(v * 65536);
const push = (...vals) => vals.flatMap((v) => [PCD.PUSHNUMBER, v]);
const spec = (special, ...args) => [...push(...args), PCD.LSPEC1 + args.length - 1, special];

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
];

// [Doruk-Aksoy] Script 1: sets both lines' activation, thrusts the player north across both and back, waits on script 7 through scripts 8's start, turns both rolled barrels, then logs every check.
export function buildScript() {
  return [
    ...callFunc(F.SetLineActivation, [REPEAT_LINE, SPAC_Cross, 1]), PCD.DROP,
    ...callFunc(F.SetLineActivation, [ONCE_LINE, SPAC_Cross, 0]), PCD.DROP,
    ...spec(LS.ThrustThing, 64, 30, 1, 0), PCD.DELAYDIRECT, 70,
    ...spec(LS.ThrustThing, 192, 30, 1, 0), PCD.DELAYDIRECT, 70,
    ...spec(LS.ACS_Execute, 8, 0), P.SCRIPTWAITDIRECT, 7, PCD.PUSHMAPVAR, 4, PCD.ASSIGNMAPVAR, 5,
    ...callFunc(ACSF.SetActorRoll, [ROLL_TID, 8192]), PCD.DROP,
    // [Doruk-Aksoy] The first barrel takes another tid, so GetActorRoll reads the second.
    ...callFunc(F.SetActivator, [ROLL_TID]), PCD.DROP, ...spec(LS.Thing_ChangeTID, 0, MOVED_TID),
    PCD.BEGINPRINT, ...push(S.older), PCD.PRINTSTRING,
    ...CHECKS.flatMap((c) => [...push(S[" "]), PCD.PRINTSTRING, ...c.words, PCD.PRINTNUMBER]),
    PCD.ENDLOG, PCD.TERMINATE];
}

// [Doruk-Aksoy] Script 3: green armour, then 10 sector damage with DAMAGE_NO_ARMOR, then the player's health and armour.
export function buildDamageScript() {
  return [...push(S.GreenArmor, 1), PCD.GIVEINVENTORY,
    ...push(ROOM_TAG, 10, S.Fire, S[""], DAMAGE_PLAYERS | DAMAGE_NO_ARMOR), P.SECTORDAMAGE,
    PCD.BEGINPRINT, ...push(S.dmg), PCD.PRINTSTRING, ...push(S[" "]), PCD.PRINTSTRING, P.PLAYERHEALTH, PCD.PRINTNUMBER,
    ...push(S[" "]), PCD.PRINTSTRING, ...push(S.BasicArmor), P.CHECKINVENTORY, PCD.PRINTNUMBER, PCD.ENDLOG, PCD.TERMINATE];
}

const ROOM = { heightfloor: 0, heightceiling: 256, texturefloor: "FLOOR4_8", textureceiling: "CEIL3_5", lightlevel: 192, id: ROOM_TAG };
export const MAPINFO = 'map MAP01 "acsolder"\n{\n\tcompat_scriptwait = 1\n\tcompat_noacsargcheck = 1\n}\n';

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
  const scripts = [
    { code: buildScript(), type: SCRIPT.CLOSED, number: 1 },
    { code: buildDamageScript(), type: SCRIPT.CLOSED, number: 3 },
    { code: [PCD.INCMAPVAR, 1, P.GETLINEROWOFFSET, PCD.ASSIGNMAPVAR, 3, PCD.TERMINATE], type: SCRIPT.CLOSED, number: 5 },
    { code: [PCD.INCMAPVAR, 2, PCD.TERMINATE], type: SCRIPT.CLOSED, number: 6 },
    { code: [...push(1), PCD.ASSIGNMAPVAR, 4, PCD.DELAYDIRECT, 5, ...push(2), PCD.ASSIGNMAPVAR, 4, PCD.TERMINATE], type: SCRIPT.CLOSED, number: 7 },
    { code: [PCD.DELAYDIRECT, 10, ...spec(LS.ACS_Execute, 7, 0), PCD.TERMINATE], type: SCRIPT.CLOSED, number: 8 },
  ];
  return pk3([{ name: "maps/MAP01.wad", data: wad(mapLumps("MAP01", m, { behavior: acsScripts(scripts, STRINGS) })) },
    { name: "mapinfo.txt", data: Buffer.from(MAPINFO, "latin1") }]);
}

// [Doruk-Aksoy] What is wrong with the log against each check's answer and script 3's health and armour.
export function judgeLog(log) {
  const text = String(log);
  const line = /older((?: -?\d+)+)/.exec(text);
  if (!line) return [`script 1 logged no checks (${text.trim().slice(0, 160)})`];
  const got = line[1].trim().split(" ").map(Number);
  if (got.length !== CHECKS.length) return [`script 1 logged ${got.length} values, not ${CHECKS.length}`];
  const faults = CHECKS.flatMap((c, i) => (got[i] === c.want ? [] : [`${c.what} is ${got[i]}, not ${c.want}`]));
  const dmg = /dmg (-?\d+) (-?\d+)/.exec(text);
  // [Doruk-Aksoy] Without DAMAGE_NO_ARMOR green armour takes a third: 93 health and 97 armour.
  if (!dmg) faults.push("script 3 logged nothing");
  else if (dmg[1] !== "90" || dmg[2] !== "100") faults.push(`sector damage with DAMAGE_NO_ARMOR left health ${dmg[1]} and armour ${dmg[2]}, not 90 and 100`);
  return faults;
}

export async function judgeLaunch(c, inst, label) {
  await cap.waitTics(c, 10);
  const heard = cap.listen(c);
  await cap.exec(c, "puke 1", { quietMs: 100 });
  await cap.waitTics(c, 200);
  // [Doruk-Aksoy] The sandbox makes the player a god, which no sector can hurt.
  for (let i = 0; i < 2 && !/(God|Degreelessness) mode off/i.test(await cap.exec(c, "god", { quietMs: 200 })); i++);
  await cap.exec(c, "puke 3", { quietMs: 300 });
  heard.off();
  const faults = judgeLog(heard.text());
  return { line: faults.length ? `FAIL ${label}: ${faults.join("; ")}` : `PASS ${label}: ${CHECKS.length} older functions and p-codes answer as UZDoom's, and DAMAGE_NO_ARMOR skips armour`, failed: faults.length ? 1 : 0 };
}

export const SIDES = [{ name: "vk" }];
export const UZDOOM_CHAIN = "wait 35;puke 1;wait 210;puke 3;wait 35;quit";

if (process.argv.includes("--uzdoom") && process.argv[1] && path.resolve(process.argv[1]) === fileURLToPath(import.meta.url)) {
  const dir = fs.mkdtempSync(path.join(os.tmpdir(), "acsolder-uzdoom-"));
  const pk3File = path.join(dir, "acsolder.pk3");
  fs.writeFileSync(pk3File, buildPk3());
  const faults = judgeLog(runUzdoom({ pk3: pk3File, map: "MAP01", chain: UZDOOM_CHAIN, dir }));
  console.log(faults.length ? `FAIL UZDoom: ${faults.join("; ")}` : `PASS UZDoom: ${CHECKS.length} checks and DAMAGE_NO_ARMOR give these answers (${dir})`);
  process.exit(faults.length ? 1 : 0);
} else {
  runScenarioIfMain(import.meta.url, () => ({ name: "acsolder", wad: buildPk3(), maps: ["MAP01"], sides: SIDES, judgeLaunch }), compareEachLaunch);
}
