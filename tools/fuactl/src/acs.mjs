// [rc4l] A BEHAVIOR lump in the old ACS0 format, so a template map can run an OPEN script without an ACS compiler.
// [Doruk-Aksoy] Or ACSE, when a script carries the CLIENTSIDE or NET flag.
import { Buffer } from "node:buffer";

// [rc4l] The p-codes templates use, numbered as in p_acs.h; ACS0 writes every code and argument as a 32-bit word.
export const PCD = { TERMINATE: 1, PUSHNUMBER: 3, LSPEC1: 4, LSPEC3DIRECT: 11, ADD: 14, SUBTRACT: 15, ANDLOGICAL: 70, ANDBITWISE: 72, MODULUS: 18, EQ: 19, NE: 20, LT: 21, GT: 22, LE: 23, GE: 24, ASSIGNSCRIPTVAR: 25, ASSIGNMAPVAR: 26, INCSCRIPTVAR: 46, PUSHMAPVAR: 29, INCMAPVAR: 47, GOTO: 52,
  IFGOTO: 53, DROP: 54, DELAY: 55, DELAYDIRECT: 56, IFNOTGOTO: 79, PUSHMAPARRAY: 207, BEGINPRINT: 85, ENDPRINT: 86, PRINTSTRING: 87, CONSOLECOMMAND: 134,
  MOREHUDMESSAGE: 159, OPTHUDMESSAGE: 160, ENDHUDMESSAGE: 161, ENDHUDMESSAGEBOLD: 162, SETHUDSIZE: 254, GETSCREENWIDTH: 250, GETSCREENHEIGHT: 251, GETCVAR: 255,
  GETSECTORFLOORZ: 261, GETSECTORCEILINGZ: 262, GETACTORFLOORZ: 259, GETACTORCEILINGZ: 282, GETLEVELINFO: 265, GETPLAYERINFO: 326, SETACTORSTATE: 334, GETSECTORLIGHTLEVEL: 281, THINGCOUNTSECTOR: 342, THINGCOUNTNAMESECTOR: 343, SETCAMERATOTEXTURE: 269, ENDLOG: 270, THINGCOUNTNAME: 288, PRINTNUMBER: 88, SETMUGSHOTSTATE: 341, CHECKPLAYERCAMERA: 344, CHANGELEVEL: 327, CALLFUNC: 351, SETFONT: 165, CHANGESKY: 266,
  TIMER: 93, TAKEINVENTORY: 145, CHECKINVENTORY: 147, DIVIDE: 17, CHANGEFLOORDIRECT: 66, LSPEC3: 6, TAGWAITDIRECT: 62, SETLINETEXTURE: 97, SETACTORPROPERTY: 245, GETACTORPROPERTY: 246, THINGCOUNT: 59, TAGSTRING: 225, PUSHWORLDARRAY: 226, GIVEINVENTORY: 143,
  GETACTORANGLE: 260, SETAMMOCAPACITY: 272, PUSHSCRIPTVAR: 28, SETRESULTVALUE: 257, PLAYERNUMBER: 247, GETACTORX: 196, GETACTORY: 197, GETACTORZ: 198, STARTTRANSLATION: 199, TRANSLATIONRANGE1: 200, TRANSLATIONRANGE2: 201, ENDTRANSLATION: 202, TRANSLATIONRANGE3: 362, TRANSLATIONRANGE4: 383, TRANSLATIONRANGE5: 384, SETACTORANGLE: 276, SETACTORPOSITION: 283,
  GETTEAMPLAYERCOUNT: 381, LSPEC5EXRESULT: 382, FUA_LSPEC5EX: 385, FUA_ACTIVATORREF: 386, FUA_ACTORINDEX: 387, CLASSIFYACTOR: 348, MORPHACTOR: 345, UNMORPHACTOR: 346, SPAWNPROJECTILE: 280,
  ASSIGNWORLDVAR: 27, PUSHWORLDVAR: 30, ASSIGNGLOBALVAR: 181, PUSHGLOBALVAR: 182, SETWEAPON: 224 };

// [rc4l] The ACS functions templates call through CALLFUNC, numbered as EACSFunctions in p_acs.cpp.
export const ACSF = { GetLineUDMFInt: 1, GetSectorUDMFInt: 5, GetSideUDMFInt: 7, SpawnSpotForced: 20, CheckActorProperty: 22, CheckSight: 35, SetActorVelocity: 23, SetUserVariable: 24, GetUserVariable: 25, CheckActorClass: 27, SpawnForced: 36, SetCVar: 53, GetUserCVar: 54, SetUserCVar: 55, LineAttack: 60, PlaySound: 61, CheckFlag: 75, GetLineActivation: 77, LumpOpen: 159, LumpGetInfo: 166, ConsolePlayerNumber: 102, GetTeamProperty: 103, LumpReadHub: 164, AddBot: 168, RemoveBot: 169, GetWadInfo: 186, SetMapUsedStatus: 187, CheckScript: 188, CheckAutomap: 189, GetSelectedInventory: 190, SetSelectedInventory: 191,
  fua_SetShaderEnabled: 24000, fua_SetShaderUniform1f: 24001, fua_SetShaderUniform2f: 24002, fua_SetShaderUniform3f: 24003,
  fua_SetShaderUniform4f: 24004, fua_SetShaderUniform1i: 24005, fua_GetActorHandle: 24020, fua_ActivatorRef: 24145, fua_ResumeLevelExit: 24220, fua_SetActorOrigin: 24036, fua_SetActorSize: 24037,
  // [Doruk-Aksoy] UZDoom's, at UZDoom's numbers (features/acs-parity).
  GetActorVelX: 9, GetActorVelY: 10, GetActorVelZ: 11, SetActorRoll: 88, QuakeEx: 91, GetMaxInventory: 93, SetSectorTerrain: 95, SpawnParticle: 96, CheckProximity: 98, CheckActorState: 99, CheckClass: 200, DamageActor: 201, SetActorFlag: 202, SetTranslation: 203, GetActorFloorTerrain: 205, StrArg: 206,
  Floor: 207, Round: 208, Ceil: 209, GetNetID: 215, SetActivatorByNetID: 216, GetLineX: 300, GetLineY: 301,
  // [Kaori-Chani] Zandronum's.
  SetActivatorToPlayer: 131,
  // [Doruk-Aksoy] ZDaemon's team scores.
  GetTeamScore: 19620, SetTeamScore: 19621 };

// [rc4l] OPEN script 1 running `code` (words), with `strings` indexed from 0 as the script's string arguments; `{ open: false, number }` makes it a closed script that `puke number` runs.
export function acs0(code, strings = [], { open = true, number = 1 } = {}) {
  return acsScripts([{ code, open, number }], strings);
}

// [Doruk-Aksoy] Script types (the thousands of an ACS0 script number) and flags, as p_acs.h numbers them; a flag is what CLIENTSIDE or NET compiles to.
export const SCRIPT = { CLOSED: 0, OPEN: 1, RESPAWN: 2, ENTER: 4, EVENT: 16 };
// [rc4l] BUSY exempts a script from the runaway limit (zandronum@b8fe8ef13df5).
export const SCRIPTF = { NET: 1, CLIENTSIDE: 2, BUSY: 4 };

// [rc4l] A script's number as SPTR keeps it: a named script's is -1 less its place among the named, as ACC numbers SNAM entries.
const sptrNumbers = (scripts) => { let k = 0; return scripts.map((s) => (s.name ? -1 - k++ : s.number ?? 1)); };

// [Doruk-Aksoy] A script's type: its own, else OPEN unless `open` is false.
const scriptType = (s) => s.type ?? ((s.open ?? true) ? SCRIPT.OPEN : SCRIPT.CLOSED);

// [rc4l] Several scripts in one lump, each { code, open, number } as acs0 takes them, their code laid end to end and sharing the strings; `args` is how many arguments a script takes into its first variables, as an EVENT script's three.
// [Doruk-Aksoy] A script may also give its `type` and `flags`; with any flags, or `enhanced` as a library is compiled, the lump is ACSE, since ACS0 has nowhere to keep them.
// [rc4l] A script given a `name` in place of a number is named, which also makes the lump ACSE, its name in SNAM.
// [Doruk-Aksoy] A script's `code` may be a function of the word it starts at, so its jumps land in its own code wherever it lies.
// [Doruk-Aksoy] `arrays` lists map arrays as { mapvar, size }, written to ARAY, which also makes the lump ACSE.
export function acsScripts(given, strings = [], { enhanced = false, arrays = [] } = {}) {
  let start = 0;
  const scripts = given.map((s) => {
    const code = typeof s.code === "function" ? s.code(start) : s.code;
    // [Doruk-Aksoy] A word that is no number (a p-code name missing from PCD) would be written as 0, a NOP that unbalances the stack, so it is refused here.
    const bad = code.findIndex((w) => typeof w !== "number" || !Number.isFinite(w));
    if (bad >= 0) throw new Error(`script ${s.name ?? s.number ?? 1}: word ${bad} is ${code[bad]}, not a number`);
    start += code.length;
    return { ...s, code };
  });
  if (enhanced || arrays.length || scripts.some((s) => s.flags || s.name)) return acseScripts(scripts, strings, arrays);
  const code = scripts.flatMap((s) => s.code);
  const strBytes = strings.map((s) => Buffer.from(`${s}\0`, "latin1"));
  const strStart = 8 + 4 * code.length;
  const strLen = strBytes.reduce((n, b) => n + b.length, 0);
  const dirOffset = strStart + Math.ceil(strLen / 4) * 4;
  const out = Buffer.alloc(dirOffset + 4 + 12 * scripts.length + 4 + 4 * strings.length);
  out.write("ACS\0", 0, "latin1");
  out.writeInt32LE(dirOffset, 4);
  code.forEach((w, i) => out.writeInt32LE(w, 8 + 4 * i));
  const offsets = [];
  let at = strStart;
  for (const b of strBytes) { b.copy(out, at); offsets.push(at); at += b.length; }
  // [rc4l] The directory: each script, its type in the thousands (1001 is script 1 of type OPEN) and where its code starts, then the string table after it.
  out.writeInt32LE(scripts.length, dirOffset);
  let address = 8;
  scripts.forEach((s, i) => {
    const entry = dirOffset + 4 + 12 * i;
    out.writeInt32LE(scriptType(s) * 1000 + (s.number ?? 1), entry);
    out.writeInt32LE(address, entry + 4);
    out.writeInt32LE(s.args ?? 0, entry + 8);
    address += 4 * s.code.length;
  });
  const table = dirOffset + 4 + 12 * scripts.length;
  out.writeInt32LE(strings.length, table);
  offsets.forEach((o, i) => out.writeInt32LE(o, table + 4 + 4 * i));
  return out;
}

// [Doruk-Aksoy] The numbered scripts of an ACSE or ACSe object, each { number, flags }, from its SPTR (12-byte entries in ACSE, 8 in the ACSe BCC writes) and SFLG.
export function objectScripts(buf) {
  const dir = buf.readUInt32LE(4);
  const stride = [buf.toString("latin1", 0, 4), buf.toString("latin1", dir - 4, dir)].includes("ACSe") ? 8 : 12;
  const chunk = (id) => {
    const i = buf.indexOf(id, 8, "latin1");
    return i < 0 ? Buffer.alloc(0) : buf.subarray(i + 8, i + 8 + buf.readUInt32LE(i + 4));
  };
  const sflg = chunk("SFLG"), flags = new Map();
  for (let o = 0; o + 4 <= sflg.length; o += 4) flags.set(sflg.readInt16LE(o), sflg.readUInt16LE(o + 2));
  const sptr = chunk("SPTR"), out = [];
  for (let o = 0; o + stride <= sptr.length; o += stride) out.push({ number: sptr.readInt16LE(o), flags: flags.get(sptr.readInt16LE(o)) || 0 });
  return out;
}

// [Doruk-Aksoy] The same scripts as an ACSE lump: the code, then SPTR (each script's number, type and address), SFLG (each flagged script's flags) and STRL (the strings, their offsets from the table's start), as FBehavior reads them.
function acseScripts(scripts, strings, arrays = []) {
  const code = scripts.flatMap((s) => s.code);
  const chunk = (id, data) => {
    const size = Buffer.alloc(4);
    size.writeUInt32LE(data.length, 0);
    return Buffer.concat([Buffer.from(id, "latin1"), size, data]);
  };
  const numbers = sptrNumbers(scripts);
  const sptr = Buffer.alloc(12 * scripts.length);
  let address = 8;
  scripts.forEach((s, i) => {
    sptr.writeInt16LE(numbers[i], 12 * i);
    sptr.writeUInt16LE(scriptType(s), 12 * i + 2);
    sptr.writeInt32LE(address, 12 * i + 4);
    sptr.writeInt32LE(s.args ?? 0, 12 * i + 8);
    address += 4 * s.code.length;
  });
  const flagged = scripts.map((s, i) => ({ s, number: numbers[i] })).filter(({ s }) => s.flags);
  const sflg = Buffer.alloc(4 * flagged.length);
  flagged.forEach(({ s, number }, i) => { sflg.writeInt16LE(number, 4 * i); sflg.writeUInt16LE(s.flags, 4 * i + 2); });
  // [rc4l] A string table as STRL (count at word 1, offsets from word 3) and SNAM (count at word 0, offsets from word 1) keep one, each offset from the table's start, padded to a word.
  const table = (list, countAt, offsetsAt) => {
    const bytes = list.map((s) => Buffer.from(`${s}\0`, "latin1"));
    const head = Buffer.alloc(4 * (offsetsAt + list.length));
    head.writeInt32LE(list.length, 4 * countAt);
    let at = head.length;
    bytes.forEach((b, i) => { head.writeInt32LE(at, 4 * (offsetsAt + i)); at += b.length; });
    const data = Buffer.concat([head, ...bytes]);
    return Buffer.concat([data, Buffer.alloc((4 - (data.length % 4)) % 4)]);
  };
  const strl = table(strings, 1, 3);
  const names = scripts.filter((s) => s.name).map((s) => s.name);
  const codeBytes = Buffer.alloc(4 * code.length);
  code.forEach((w, i) => codeBytes.writeInt32LE(w, 4 * i));
  const header = Buffer.alloc(8);
  header.write("ACSE", 0, "latin1");
  header.writeInt32LE(8 + codeBytes.length, 4);
  // [Doruk-Aksoy] ARAY: each map array's map variable and size, two words apiece.
  const aray = Buffer.alloc(8 * arrays.length);
  arrays.forEach((a, i) => { aray.writeInt32LE(a.mapvar, 8 * i); aray.writeInt32LE(a.size, 8 * i + 4); });
  return Buffer.concat([header, codeBytes, chunk("SPTR", sptr), chunk("SFLG", sflg), chunk("STRL", strl), ...(names.length ? [chunk("SNAM", table(names, 0, 1))] : []),
    ...(arrays.length ? [chunk("ARAY", aray)] : [])]);
}

// [rc4l] The words that call action special `special` with up to five arguments, as `Special(a, b, c)` compiles.
export function callSpecial(special, args) {
  if (args.length < 1 || args.length > 5) throw new Error(`a special takes 1 to 5 arguments, not ${args.length}`);
  // [Doruk-Aksoy] A name missing from SPECIAL arrives undefined and would compile to special 0, a silent no-op.
  if (!Number.isInteger(special)) throw new Error(`a special's number must be an integer, not ${special}`);
  return [...args.flatMap((a) => [PCD.PUSHNUMBER, a]), PCD.LSPEC1 + args.length - 1, special];
}

// [Doruk-Aksoy] The words of `CreateTranslation(number, "a:b=c:d", ...)`, each range [a, b, c, d] mapping palette indices a..b onto c..d, or
// { op, args } another range opcode's arguments (TRANSLATIONRANGE4's start, end, r, g, b).
export function createTranslation(number, ranges) {
  const words = (r) => (Array.isArray(r) ? { op: "TRANSLATIONRANGE1", args: r } : r);
  return [PCD.PUSHNUMBER, number, PCD.STARTTRANSLATION,
    ...ranges.map(words).flatMap(({ op, args }) => [...args.flatMap((v) => [PCD.PUSHNUMBER, v]), PCD[op]]), PCD.ENDTRANSLATION];
}

// [rc4l] The words of `Print(s:strings[i])`.
export function printString(i) {
  return [PCD.BEGINPRINT, PCD.PUSHNUMBER, i, PCD.PRINTSTRING, PCD.ENDPRINT];
}

// [Doruk-Aksoy] HUDMSG_ALPHA, the type flag that takes the message's alpha as its last optional argument.
export const HUDMSG_ALPHA = 0x10000000;
// [Doruk-Aksoy] HudMessage drawn added to the screen rather than blended over it.
export const HUDMSG_ADDBLEND = 0x20000000;

// [rc4l] The words of `HudMessage(s:strings[i]; type, id, color, x, y, holdTime)`, the last three in map units as 16.16 fixed point, and with `fade` a fade-out of that many seconds.
// [Doruk-Aksoy] With `alpha`, drawn at that alpha (HUDMSG_ALPHA), after the fade when there is one; with `bold`, HudMessageBold, for every player.
export function hudMessage(i, { type = 0, id = 0, color = 0, x = 0.5, y = 0.5, hold = 1, fade = null, alpha = null, bold = false } = {}) {
  const fixed = (v) => Math.round(v * 65536);
  const opts = [fade, alpha].filter((v) => v !== null);
  return [PCD.BEGINPRINT, PCD.PUSHNUMBER, i, PCD.PRINTSTRING, PCD.MOREHUDMESSAGE,
    ...[alpha === null ? type : type | HUDMSG_ALPHA, id, color, fixed(x), fixed(y), fixed(hold)].flatMap((v) => [PCD.PUSHNUMBER, v]),
    ...(opts.length ? [PCD.OPTHUDMESSAGE, ...opts.flatMap((v) => [PCD.PUSHNUMBER, fixed(v)])] : []), bold ? PCD.ENDHUDMESSAGEBOLD : PCD.ENDHUDMESSAGE];
}

// [Doruk-Aksoy] The words of `SetHudSize(width, height, statusbar)`, HudMessage's coordinates then in that many units.
export function setHudSize(width, height, statusbar = false) {
  return [PCD.PUSHNUMBER, width, PCD.PUSHNUMBER, height, PCD.PUSHNUMBER, statusbar ? 1 : 0, PCD.SETHUDSIZE];
}

// [rc4l] The words of `ConsoleCommand(strings[i])`, which the engine pops as three words, the string first.
export function consoleCommand(i) {
  return [PCD.PUSHNUMBER, i, PCD.PUSHNUMBER, 0, PCD.PUSHNUMBER, 0, PCD.CONSOLECOMMAND];
}

// [rc4l] The words that jump to word `index` of the script, which ACS0 addresses by its byte offset in the lump.
export function gotoWord(index) {
  return [PCD.GOTO, 8 + 4 * index];
}

// [rc4l] The words of an ACS function called with these pushed arguments (string arguments as their string index), its result left on the stack.
export function callFunc(fn, args) {
  return [...args.flatMap((a) => (Array.isArray(a) ? a : [PCD.PUSHNUMBER, a])), PCD.CALLFUNC, args.length, fn];
}

// [Doruk-Aksoy] The words of `SetCVar(strings[i], GetCVar(strings[i]) + n)`, its result dropped: a CVARINFO counter a scenario reads back, n negative to take away.
export function addToCVar(i, n) {
  return [PCD.PUSHNUMBER, i, PCD.PUSHNUMBER, i, PCD.GETCVAR, PCD.PUSHNUMBER, n, PCD.ADD, PCD.CALLFUNC, 2, ACSF.SetCVar, PCD.DROP];
}

// [Doruk-Aksoy] addToCVar(i, 1).
export function incrementCVar(i) {
  return addToCVar(i, 1);
}

// [rc4l] A script built word by word with named jump targets, resolved to ACS0 byte offsets by words().
export class AcsScript {
  constructor() { this.parts = []; this.labels = new Map(); }
  // [rc4l] Words as they are, p-codes and their arguments.
  emit(...words) { this.parts.push(...words); return this; }
  // [rc4l] Names the next word as a jump target.
  label(name) { this.labels.set(name, this.parts.length); return this; }
  // [rc4l] A jump (GOTO, IFGOTO, IFNOTGOTO) to a named target, resolved once the script is done.
  jump(pcd, name) { this.parts.push(pcd, { label: name }); return this; }
  // [rc4l] The script's words, every jump target turned into its byte offset, `at` the word the script starts at when others precede it in the lump; a target never named throws.
  words(at = 0) {
    return this.parts.map((w) => {
      if (typeof w === "number") return w;
      if (!this.labels.has(w.label)) throw new Error(`no label ${w.label}`);
      return 8 + 4 * (at + this.labels.get(w.label));
    });
  }
}

// [rc4l] A puke judged by the cvar named strings[0]: 1 for running, then 2^(k+1) for each check k, [what, kind, arg, want], whose read[kind](arg) words leave a value other than want, all read delayTics after it starts.
// [Doruk-Aksoy] `at` is the word the script starts at in its lump; acsScripts gives it to a `code: (at) => checksScript(..., { at })`.
export function checksScript(checks, read, { delayTics = 0, at = 0 } = {}) {
  const s = new AcsScript().emit(...addToCVar(0, 1));
  if (delayTics) s.emit(PCD.DELAYDIRECT, delayTics);
  checks.forEach(([, kind, arg, want], k) => {
    s.emit(...read[kind](arg), PCD.PUSHNUMBER, want, PCD.EQ).jump(PCD.IFGOTO, `ok${k}`).emit(...addToCVar(0, 2 ** (k + 1))).label(`ok${k}`);
  });
  return s.emit(PCD.TERMINATE).words(at);
}

// [rc4l] The names of the checks a checksScript cvar's value says failed.
export function failedChecks(checks, value) {
  return checks.filter((_, k) => (value >> (k + 1)) & 1).map(([what]) => what);
}

// [Doruk-Aksoy] A checksScript counter cvar's value out of the console's answer to it, or null when it printed none.
export function counterValue(text, cvar) {
  const m = new RegExp(`"${cvar}" is "(-?\\d+)"`).exec(String(text));
  return m ? Number(m[1]) : null;
}

// [Doruk-Aksoy] The failures a checksScript counter's value shows: that none ran, or each failed check by name.
export function judgeChecksCounter(checks, value) {
  return value === null || value < 1 ? ["the checks never ran"] : failedChecks(checks, value);
}

// [rc4l] The scenario counter for a checksScript puke leaving its count in cvar, checksFor(map) giving each map's checks so a failure names them.
export function checksCounter(cvar, checksFor) {
  return { command: cvar, label: "1 for the puke, plus 2^(k+1) for each failing check k", pattern: `"${cvar}" is "(-?\\d+)"`, ceiling: 1, floor: 1,
    explain: (map, value) => (value < 1 ? ["the puke never ran"] : failedChecks(checksFor(map), value)) };
}
