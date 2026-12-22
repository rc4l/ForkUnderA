// [Doruk-Aksoy] fua_GetActorMove, fua_GetActorMoveTic and fua_InterruptActorMove (features/move-record): exit 0 when a +FUA_RECORDSTATEBITS monster's missile move
// reads 2 from its start tic, an interrupt puts back the GHOST, NOGRAVITY, alpha, render style and gravity its states changed while keeping a NOPAIN a script set
// mid-move, and sends it to the state asked for; a melee move reads 1 and its interrupt goes to See; a monster without the flag reads 0 mid-move and keeps its
// changes; offline, and on a snapshot server whose client draws the interrupted monster restored and the unflagged one changed.
//
// usage:  node scenarios/moverecord.mjs
import { UdmfMap, wad, mapLumps, pk3 } from "../src/udmf.mjs";
import { acsScripts, callFunc, AcsScript, ACSF, PCD, SCRIPT } from "../src/acs.mjs";
import { runScenarioIfMain, compareOfflineAndOnline, MUTE } from "../src/template.mjs";
import { onSnapshots, runSteps, result, actorRows, who } from "../src/netacs.mjs";
import * as cap from "../src/capture.mjs";

export const FN = { GetActorMove: 24142, GetActorMoveTic: 24143, InterruptActorMove: 24144 };
const ONE = 65536;
const APROP = { Alpha: 3, RenderStyle: 4, Gravity: 15 };
export const TID = { missile: 5, melee: 6, plain: 7, ruler: 8 };
// [Doruk-Aksoy] How long a monster gets to start its move, and how far into the missile move's hold the script waits before it sets NOPAIN and interrupts.
export const WAKE_TICS = 350, INTO_HOLD = 4, HOLD_TICS = 105;
export const STRINGS = ["mr", " ", "GHOST", "NOGRAVITY", "NOPAIN", "Hold", "See", "mrbase", "mrmid", "mrout", "mrmelee", "mrplain", "mrnone"];
const S = Object.fromEntries(STRINGS.map((s, i) => [s, i]));

// [Doruk-Aksoy] A missile move that turns GHOST, half translucent, NOGRAVITY and light, chasing partway, then holds; every attack check succeeds at once.
const missileMove = `\tMissile:\n\t\tPOSS E 2 A_FaceTarget\n\t\tPOSS E 1 A_ChangeFlag("GHOST", 1)\n\t\tPOSS E 1 A_SetTranslucent(0.5)\n\t\tPOSS E 1 A_ChangeFlag("NOGRAVITY", 1)\n`
  + `\t\tPOSS E 1 A_SetGravity(0.25)\n\t\tPOSS F 1 A_Chase("None", "None")\n\t\tPOSS E ${HOLD_TICS}\n`;
// [Doruk-Aksoy] The end of a well-made move, which undoes what it changed before walking again, so each move starts from the monster's own looks.
const undoMove = `\t\tPOSS E 1 A_ChangeFlag("GHOST", 0)\n\t\tPOSS E 1 A_SetRenderStyle(1.0, STYLE_Normal)\n\t\tPOSS E 1 A_ChangeFlag("NOGRAVITY", 0)\n\t\tPOSS E 1 A_SetGravity(1.0)\n`;
const awake = "\tMonster\n\t+LOOKALLAROUND\n\tReactionTime 0\n\tMinMissileChance 0\n\t+MISSILEMORE\n\t+MISSILEEVENMORE\n\tRadius 20\n\tHeight 56\n\tSpeed 0\n";
const lookAndChase = "\tSpawn:\n\t\tPOSS A 1 A_Look\n\t\tloop\n\tSee:\n\t\tPOSS A 2\n\t\tPOSS AB 2 A_Chase\n\t\tgoto See+1\n";
export const DECORATE = [
  `actor ZxMrMissile 20610\n{\n${awake}\t+FUA_RECORDSTATEBITS\n\tstates\n\t{\n${lookAndChase}${missileMove}${undoMove}\t\tgoto See\n\tHold:\n\t\tPOSS H -1\n\t\tstop\n\t}\n}`,
  `actor ZxMrMelee 20611\n{\n${awake}\t+FUA_RECORDSTATEBITS\n\tMeleeRange 4096\n\tstates\n\t{\n${lookAndChase}\tMelee:\n\t\tPOSS E 2 A_FaceTarget\n\t\tPOSS E ${HOLD_TICS}\n\t\tgoto See\n\t}\n}`,
  `actor ZxMrPlain 20612\n{\n${awake}\tstates\n\t{\n${lookAndChase}${missileMove}\t\tPOSS E -1\n\t\tstop\n\t}\n}`,
  "actor ZxMrRuler 20613\n{\n\tRadius 4\n\tHeight 4\n\tstates\n\t{\n\tSpawn:\n\t\tPOSS A -1\n\t\tstop\n\t}\n}",
].join("\n");

const flag = (tid, name) => callFunc(ACSF.CheckFlag, [tid, S[name]]);
const prop = (tid, p) => [PCD.PUSHNUMBER, tid, PCD.PUSHNUMBER, p, PCD.GETACTORPROPERTY];
const move = (tid) => callFunc(FN.GetActorMove, [tid]);
const moveTic = (tid) => callFunc(FN.GetActorMoveTic, [tid]);
// [Doruk-Aksoy] The six values a move changes or a script sets: GHOST, NOGRAVITY, NOPAIN, alpha, render style and gravity.
const looks = (tid) => [flag(tid, "GHOST"), flag(tid, "NOGRAVITY"), flag(tid, "NOPAIN"), prop(tid, APROP.Alpha), prop(tid, APROP.RenderStyle), prop(tid, APROP.Gravity)];
const log = (tag, values) => [PCD.BEGINPRINT, PCD.PUSHNUMBER, S[tag], PCD.PRINTSTRING,
  ...values.flatMap((v) => [PCD.PUSHNUMBER, S[" "], PCD.PRINTSTRING, ...v, PCD.PRINTNUMBER]), PCD.ENDLOG];
const timer = [PCD.TIMER];
const inState = (tid, name) => callFunc(ACSF.CheckActorState, [tid, S[name], 0]);
const interrupt = (tid, state) => callFunc(FN.InterruptActorMove, state === undefined ? [tid] : [tid, S[state]]);

// [Doruk-Aksoy] Waits a tic at a time, up to WAKE_TICS, until `words` leave a true value, counting in script variable `v`; logs "mrnone" with `tag` when it never does.
function waitFor(s, words, v, tag) {
  return s.label(`${tag}wait`).emit(...words).jump(PCD.IFGOTO, `${tag}go`)
    .emit(PCD.DELAYDIRECT, 1, PCD.INCSCRIPTVAR, v, PCD.PUSHSCRIPTVAR, v, PCD.PUSHNUMBER, WAKE_TICS, PCD.LT).jump(PCD.IFGOTO, `${tag}wait`)
    .emit(...log("mrnone", [[PCD.PUSHNUMBER, S[tag]]])).label(`${tag}go`);
}

// [Doruk-Aksoy] Script 1: the ruler's looks; the missile move's start, its looks mid-move and after an interrupt to Hold with NOPAIN set between;
// the melee move's kind and its interrupt to See; the unflagged monster's kind and looks once it turns GHOST.
export const script1 = (at) => {
  const s = new AcsScript().emit(...log("mrbase", looks(TID.ruler)));
  // [Doruk-Aksoy] A fresh missile move, begun this tic or the last as the script and the monster think in either order, so the hold is still ahead.
  waitFor(s, [...move(TID.missile), PCD.PUSHNUMBER, 2, PCD.EQ, PCD.TIMER, ...moveTic(TID.missile), PCD.SUBTRACT, PCD.PUSHNUMBER, 1, PCD.LE, PCD.ANDLOGICAL], 0, "mrmid");
  s.emit(PCD.DELAYDIRECT, 6 + INTO_HOLD, ...callFunc(ACSF.SetActorFlag, [TID.missile, S.NOPAIN, 1]), PCD.DROP,
    ...log("mrmid", [move(TID.missile), moveTic(TID.missile), timer, ...looks(TID.missile)]),
    ...log("mrout", [interrupt(TID.missile, "Hold"), move(TID.missile), moveTic(TID.missile), inState(TID.missile, "Hold"), ...looks(TID.missile),
      interrupt(TID.missile)]));
  waitFor(s, [...move(TID.melee), PCD.PUSHNUMBER, 1, PCD.EQ], 1, "mrmelee");
  s.emit(...log("mrmelee", [move(TID.melee), interrupt(TID.melee), move(TID.melee), inState(TID.melee, "See")]));
  waitFor(s, flag(TID.plain, "GHOST"), 2, "mrplain");
  s.emit(...log("mrplain", [move(TID.plain), interrupt(TID.plain), ...looks(TID.plain)]), PCD.TERMINATE);
  return s.words(at);
};

export function buildMoveRecordPk3() {
  const m = new UdmfMap();
  m.room(0, 0, 1024, 1024, { heightfloor: 0, heightceiling: 256, texturefloor: "FLOOR4_8", textureceiling: "CEIL3_5", lightlevel: 192 },
    () => ({ side: { texturemiddle: "STARTAN2" } }));
  for (const [type, x] of [[1, 448], [2, 512], [3, 576]]) m.thing({ x, y: 64, angle: 90, type });
  m.thing({ x: 512, y: 640, angle: 270, type: 20610, id: TID.missile });
  m.thing({ x: 256, y: 640, angle: 270, type: 20611, id: TID.melee });
  m.thing({ x: 768, y: 640, angle: 270, type: 20612, id: TID.plain });
  m.thing({ x: 512, y: 960, angle: 270, type: 20613, id: TID.ruler });
  const behavior = acsScripts([{ code: script1, type: SCRIPT.CLOSED, number: 1 }], STRINGS);
  return pk3([{ name: "maps/MAP01.wad", data: wad(mapLumps("MAP01", m, { behavior })) }, { name: "decorate.txt", data: Buffer.from(DECORATE, "latin1") }]);
}

const LINES = { mrbase: 6, mrmid: 9, mrout: 11, mrmelee: 4, mrplain: 8, mrnone: 1 };

// [Doruk-Aksoy] Each tagged line a log holds, as its numbers.
export function readLines(text) {
  const out = {};
  for (const [tag, n] of Object.entries(LINES)) {
    const m = new RegExp(`(?:^|\\n)${tag}((?: -?\\d+){${n}})(?=\\r?\\n|$)`).exec(String(text));
    out[tag] = m ? m[1].trim().split(" ").map(Number) : null;
  }
  return out;
}

// [Doruk-Aksoy] GetActorProperty's APROP_RenderStyle numbers for STYLE_Normal and STYLE_Translucent.
export const STYLE = { normal: 1, translucent: 64 };
const LOOKS = ["GHOST", "NOGRAVITY", "NOPAIN", "alpha", "render style", "gravity"];
const differ = (what, got, want) => got.flatMap((v, i) => (v === want[i] ? [] : [`${what} ${LOOKS[i]} ${v}, not ${want[i]}`]));

// [Doruk-Aksoy] What is wrong with the script's lines, against the ruler's untouched looks.
export function moveFaults(lines) {
  const faults = [];
  if (lines.mrnone) faults.push(`${STRINGS[lines.mrnone[0]]}: its move never started within ${WAKE_TICS} tics`);
  const base = lines.mrbase;
  if (!base) return [...faults, "no mrbase line"];
  faults.push(...differ("the ruler's", base, [0, 0, 0, ONE, STYLE.normal, ONE]));
  const [half, quarter] = [ONE / 2, ONE / 4];
  if (!lines.mrmid) faults.push("no mrmid line");
  else {
    const [kind, tic, now, ...mid] = lines.mrmid;
    if (kind !== 2) faults.push(`mid-move fua_GetActorMove read ${kind}, not 2`);
    if (tic < 0 || now - tic < 6 + INTO_HOLD || now - tic > 6 + INTO_HOLD + 1) faults.push(`the move started at tic ${tic}, ${now - tic} tics before tic ${now}`);
    faults.push(...differ("mid-move", mid, [1, 1, 1, half, STYLE.translucent, quarter]));
  }
  if (!lines.mrout) faults.push("no mrout line");
  else {
    const [count, kind, tic, held, ...rest] = lines.mrout;
    const out = rest.slice(0, 6), again = rest[6];
    if (count !== 1) faults.push(`fua_InterruptActorMove returned ${count}, not 1`);
    if (kind !== 0 || tic !== -1) faults.push(`after the interrupt the move read ${kind} from tic ${tic}, not 0 from -1`);
    if (held !== 1) faults.push("the interrupt did not send the monster to Hold");
    faults.push(...differ("after the interrupt", out, [0, 0, 1, ONE, STYLE.normal, ONE]));
    if (again !== 0) faults.push(`a second interrupt returned ${again}, not 0`);
  }
  if (!lines.mrmelee) faults.push("no mrmelee line");
  else {
    const [kind, count, after, see] = lines.mrmelee;
    if (kind !== 1 || count !== 1 || after !== 0 || see !== 1) faults.push(`the melee move read ${kind}, its interrupt returned ${count}, then read ${after}, in See ${see}; not 1, 1, 0, 1`);
  }
  if (!lines.mrplain) faults.push("no mrplain line");
  else {
    const [kind, count, ...plain] = lines.mrplain;
    if (kind !== 0 || count !== 0) faults.push(`the unflagged monster's move read ${kind} and its interrupt returned ${count}, not 0 and 0`);
    faults.push(...differ("the unflagged monster's", plain, [1, 1, 0, half, STYLE.translucent, quarter]));
  }
  return faults;
}

const PASSED = "the missile move read 2 from its start tic, its interrupt put back GHOST, NOGRAVITY, alpha, style and gravity, kept NOPAIN and went to Hold; the melee move read 1 and went to See; the unflagged monster read 0 and kept its changes";
const TICS = 3 * WAKE_TICS;

export async function judgeLaunch(c, inst, label) {
  await cap.waitTics(c, 5);
  const heard = cap.listen(c);
  await cap.exec(c, "puke 1", { quietMs: 60 });
  await cap.waitTics(c, TICS);
  heard.off();
  return result(label, moveFaults(readLines(heard.text())), PASSED);
}

// [Doruk-Aksoy] How far a client's alpha may be off, as snapshot level 2 sends it in 8 bits.
const ALPHA_SLACK = 1 / 64;
const near = (a, b) => Math.abs(a - b) <= ALPHA_SLACK;

// [Doruk-Aksoy] A class's row as a client draws it: its snapshot mirror where it has one, else its own actor.
const drawn = (rows, cls) => rows.find((r) => r.c === cls && r.mirror === 1) || rows.find((r) => r.c === cls);

// [Doruk-Aksoy] What a client's rows say wrong: the interrupted monster drawn as the ruler is, and the unflagged one with its move's alpha, style and gravity.
// [Doruk-Aksoy] A snapshot mirror always holds NOGRAVITY of its own, so the drawn fields alone are judged.
export function clientFaults(rows) {
  const missile = drawn(rows, "ZxMrMissile"), plain = drawn(rows, "ZxMrPlain"), ruler = drawn(rows, "ZxMrRuler");
  if (!missile || !plain || !ruler) return ["the client holds no ZxMrMissile, ZxMrPlain or ZxMrRuler"];
  const faults = [];
  const looks = (r) => `alpha ${r.alpha}, style ${r.style}, gravity ${r.grav ?? 1}`;
  if (!near(missile.alpha, 1) || missile.style !== ruler.style || (missile.grav ?? 1) !== 1) faults.push(`the interrupted monster is drawn at ${looks(missile)}, not 1, ${ruler.style}, 1`);
  if (!near(plain.alpha, 0.5) || plain.style === ruler.style || (plain.grav ?? 1) !== 0.25) faults.push(`the unflagged monster is drawn at ${looks(plain)}, not its move's 0.5, translucent, 0.25`);
  return faults;
}

export const CONFIGS = onSnapshots([{ name: "snap", players: 1, observers: 0 }, { name: "snap3", players: 1, observers: 0, serverCvars: { fua_snap_nolegacy: 3 } }]);

// [Doruk-Aksoy] Script 1 on the server, judged by its log, then each client's view of the two missile monsters a second later.
export async function judgeNetplay(set, label, _ctx, deps = {}) {
  const { run = runSteps, waitTics = cap.waitTics, rows = actorRows } = deps;
  await waitTics(set.server.c, 5);
  const logs = await run(set, [{ script: 1, tags: ["mr"], tics: TICS, clients: false }], { by: set.server });
  const faults = [...logs].filter(([m]) => m.role === "server").flatMap(([m, l]) => moveFaults(readLines(l.mr)).map((f) => `${who(m)}: ${f}`));
  await waitTics(set.server.c, 35);
  for (const m of set.clients) faults.push(...clientFaults(await rows(m.c, { mirrors: 1 })).map((f) => `${who(m)}: ${f}`));
  return result(label, faults, `${PASSED}, on the server, and each client draws both as the server holds them`);
}

export const SIDES = [{ name: "vk", launchCvars: { ...MUTE, sv_nomonsters: 0 } }];

runScenarioIfMain(import.meta.url, () => ({ name: "moverecord", wad: buildMoveRecordPk3(), maps: ["MAP01"], sides: SIDES, configs: CONFIGS, judgeLaunch, judgeNetplay }),
  compareOfflineAndOnline);
