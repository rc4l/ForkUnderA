// [Doruk-Aksoy] Sub-tic phases (features/subtic): exit 0 when, over WINDOW tics, actors whose phases play at their own speeds ran their See frame exactly
// WINDOW / cycle times: a class speed on Missile reaching a custom label fua_AnimPhase gives Missile, a fua_NoScale frame keeping its time, an actor's own
// A_fua_SetAnimSpeed, ACS's fua_SetAnimSpeed by tid read back by tid and by handle, and fua_MinAnimTics holding a run of four 1-tic frames at 2 tics.
// A build without the feature fails to load the properties.
//
// usage:  node scenarios/subticphase.mjs
import { UdmfMap, wad, mapLumps, pk3 } from "../src/udmf.mjs";
import { acsScripts, callFunc, AcsScript, PCD, SCRIPT } from "../src/acs.mjs";
import { runScenarioIfMain, compareEachLaunch, MUTE } from "../src/template.mjs";
import * as cap from "../src/capture.mjs";

const GET_USER_VARIABLE = 25;
// [Doruk-Aksoy] 336 tics is a whole number of every cycle (12, 16 and 2 tics), so the counts are exact wherever the reads fall.
export const WINDOW = 336;
export const STRINGS = ["sp", " ", "user_n", "sg", "See", "Charge"];
const S = Object.fromEntries(STRINGS.map((s, i) => [s, i]));

const COUNT = 'A_SetUserVar("user_n", user_n + 1)';
// [Doruk-Aksoy] See, then the unknown label Charge, then Missile with a fua_NoScale frame, each 4 tics as written.
const CYCLE = (spawn) => `\tSpawn:\n\t\tTNT1 A 0 ${spawn}\n\t\tgoto See\n\tSee:\n\t\tTNT1 A 4 ${COUNT}\n\t\tgoto Charge\n\tCharge:\n\t\tTNT1 A 4\n\t\tgoto Missile\n\tMissile:\n\t\tTNT1 A 4\n\t\tTNT1 A 4 fua_NoScale\n\t\tgoto See`;

// [Doruk-Aksoy] Each counter's tid, its class's lines and states, and its See frames in WINDOW tics.
export const COUNTERS = [
  // [Doruk-Aksoy] Missile at 2 reaches Charge through fua_AnimPhase and spares the fua_NoScale frame: 4 + 2 + 2 + 4.
  { tid: 1, name: "ZxSpPhases", lines: 'fua_AnimSpeed "Missile", 2\n\tfua_AnimPhase "Charge", "Missile"', states: CYCLE(""), runs: WINDOW / 12 },
  // [Doruk-Aksoy] Its own See at 2 reaches Charge, which keeps the See phase: 2 + 2 + 4 + 4.
  { tid: 2, name: "ZxSpSelf", lines: "", states: CYCLE('NoDelay A_fua_SetAnimSpeed("See", 2)'), runs: WINDOW / 12 },
  // [Doruk-Aksoy] No speeds: 16.
  { tid: 3, name: "ZxSpPlain", lines: "", states: CYCLE(""), runs: WINDOW / 16 },
  // [Doruk-Aksoy] Everything at 20, held to 2 tics for its 4-tic Spawn run.
  // [Doruk-Aksoy] See at 2 from ACS, as ZxSpSelf.
  { tid: 5, name: "ZxSpAcs", lines: "", states: CYCLE(""), runs: WINDOW / 12 },
  { tid: 4, name: "ZxSpMin", lines: 'fua_AnimSpeed "*", 20\n\tfua_MinAnimTics "*", 2', states: `\tSpawn:\n\t\tTNT1 A 1 ${COUNT}\n\t\tTNT1 AAA 1\n\t\tloop`, runs: WINDOW / 2 },
];

export const DECORATE = COUNTERS.map((k, i) =>
  `actor ${k.name} ${20720 + i}\n{\n\t+NOGRAVITY\n\t+NOBLOCKMAP\n\t+NOINTERACTION\n\t${k.lines}\n\tvar int user_n;\n\tstates\n\t{\n${k.states}\n\t}\n}`).join("\n");

const counts = () => [PCD.BEGINPRINT, PCD.PUSHNUMBER, S.sp, PCD.PRINTSTRING,
  ...COUNTERS.flatMap((k) => [PCD.PUSHNUMBER, S[" "], PCD.PRINTSTRING, ...callFunc(GET_USER_VARIABLE, [k.tid, S.user_n]), PCD.PRINTNUMBER]), PCD.ENDLOG];

// [Doruk-Aksoy] Script 1: every counter logged, then again WINDOW tics later.
export const script1 = (at) => new AcsScript().emit(...counts(), PCD.DELAYDIRECT, WINDOW, ...counts(), PCD.TERMINATE).words(at);

const SET_ANIM_SPEED = 24120, GET_ANIM_SPEED = 24121, GET_ACTOR_HANDLE = 24020;
const printNumber = (words) => [PCD.PUSHNUMBER, S[" "], PCD.PRINTSTRING, ...words, PCD.PRINTNUMBER];
// [Doruk-Aksoy] Script 2, run first: ZxSpAcs's See set to 2 by tid, a set of an unknown phase, and the speed read back by tid and by reference.
export const ACS_LINE = [1, 0, 131072, 131072];
export const script2 = (at) => new AcsScript().emit(PCD.BEGINPRINT, PCD.PUSHNUMBER, S.sg, PCD.PRINTSTRING,
  ...printNumber(callFunc(SET_ANIM_SPEED, [S.See, 2 * 65536, 5])),
  ...printNumber(callFunc(SET_ANIM_SPEED, [S.Charge, 2 * 65536, 5])),
  ...printNumber(callFunc(GET_ANIM_SPEED, [S.See, 5])),
  ...printNumber(callFunc(GET_ANIM_SPEED, [S.See, callFunc(GET_ACTOR_HANDLE, [5])])),
  PCD.ENDLOG, PCD.TERMINATE).words(at);

export function buildPhasePk3() {
  const m = new UdmfMap();
  m.room(0, 0, 512, 512, { heightfloor: 0, heightceiling: 256, texturefloor: "FLOOR4_8", textureceiling: "CEIL3_5", lightlevel: 192 },
    () => ({ side: { texturemiddle: "STARTAN2" } }));
  m.thing({ x: 64, y: 64, angle: 90, type: 1 });
  COUNTERS.forEach((k, i) => m.thing({ x: 128 + 48 * i, y: 256, angle: 0, type: 20720 + i, id: k.tid }));
  const behavior = acsScripts([{ code: script1, type: SCRIPT.CLOSED, number: 1 }, { code: script2, type: SCRIPT.CLOSED, number: 2 }], STRINGS);
  return pk3([{ name: "maps/MAP01.wad", data: wad(mapLumps("MAP01", m, { behavior })) }, { name: "decorate.txt", data: Buffer.from(DECORATE, "latin1") }]);
}

// [Doruk-Aksoy] The count lines a log holds, each a list of COUNTERS' values.
export function readCounts(text) {
  const re = new RegExp(`(?:^|\\n)sp((?: -?\\d+){${COUNTERS.length}})`, "g");
  return [...String(text).matchAll(re)].map((m) => m[1].trim().split(" ").map(Number));
}

// [Doruk-Aksoy] The ACS line a log holds: the two sets' results and the two reads.
export function readAcsLine(text) {
  const m = /(?:^|\n)sg((?: -?\d+){4})/.exec(String(text));
  return m ? m[1].trim().split(" ").map(Number) : null;
}

// [Doruk-Aksoy] What is wrong with the counts: each counter's See frames over the window against its cycle, and the ACS line.
export function phaseFaults(lines, acs = ACS_LINE) {
  const acsFaults = acs === null ? ["logged no ACS line"] : acs.join(" ") === ACS_LINE.join(" ") ? [] : [`ACS logged ${acs.join(" ")}, not ${ACS_LINE.join(" ")}`];
  if (lines.length < 2) return [`logged ${lines.length} count lines, not 2`, ...acsFaults];
  const [a, b] = lines;
  return [...COUNTERS.flatMap((k, i) => (b[i] - a[i] === k.runs ? [] : [`${k.name} counted ${b[i] - a[i]} in ${WINDOW} tics, not ${k.runs}`])), ...acsFaults];
}

export async function judgeLaunch(c, inst, label) {
  await cap.waitTics(c, 10);
  const heard = cap.listen(c);
  await cap.exec(c, "puke 2", { quietMs: 60 });
  await cap.exec(c, "puke 1", { quietMs: 60 });
  await cap.waitTics(c, WINDOW + 10);
  heard.off();
  const faults = phaseFaults(readCounts(heard.text()), readAcsLine(heard.text()));
  return { line: faults.length ? `FAIL ${label}: ${faults.join("; ")}` : `PASS ${label}: over ${WINDOW} tics each actor's phases ran at their own speeds`, failed: faults.length ? 1 : 0 };
}

export const SIDES = [{ name: "vk", launchCvars: { ...MUTE } }];

runScenarioIfMain(import.meta.url, () => ({ name: "subticphase", wad: buildPhasePk3(), maps: ["MAP01"], sides: SIDES, judgeLaunch }), compareEachLaunch);
