// [Doruk-Aksoy] Sub-tic frame durations (features/subtic): exit 0 when, over WINDOW tics, actors looping one frame of 0.25, 0.5 and 1.25 tics, of
// fua_Seconds(0.1) and of 3 whole tics each ran their frame's code pointer exactly WINDOW / duration times. A build without the feature fails to load the
// decimal durations.
//
// usage:  node scenarios/subtictiming.mjs
import { UdmfMap, wad, mapLumps, pk3 } from "../src/udmf.mjs";
import { acsScripts, callFunc, AcsScript, PCD, SCRIPT } from "../src/acs.mjs";
import { runScenarioIfMain, compareEachLaunch, MUTE } from "../src/template.mjs";
import * as cap from "../src/capture.mjs";

const GET_USER_VARIABLE = 25;
// [Doruk-Aksoy] 210 tics is a whole number of every loop's periods (0.25, 0.5, 1.25 and 3.5 tics, and 3), so the counts are exact wherever the reads fall.
export const WINDOW = 210;
export const STRINGS = ["st", " ", "user_n"];
const S = Object.fromEntries(STRINGS.map((s, i) => [s, i]));

// [Doruk-Aksoy] Each counter's tid, duration as DECORATE writes it, and the frames it runs in WINDOW tics.
export const COUNTERS = [
  { tid: 1, name: "ZxStQuarter", duration: "0.25", runs: WINDOW * 4 },
  { tid: 2, name: "ZxStHalf", duration: "0.5", runs: WINDOW * 2 },
  { tid: 3, name: "ZxStOneQuarter", duration: "1.25", runs: (WINDOW * 4) / 5 },
  { tid: 4, name: "ZxStSeconds", duration: "fua_Seconds(0.1)", runs: (WINDOW * 2) / 7 },
  { tid: 5, name: "ZxStWhole", duration: "3", runs: WINDOW / 3 },
];

export const DECORATE = COUNTERS.map((k, i) =>
  `actor ${k.name} ${20700 + i}\n{\n\t+NOGRAVITY\n\t+NOBLOCKMAP\n\t+NOINTERACTION\n\tvar int user_n;\n\tstates\n\t{\n\tSpawn:\n\t\tTNT1 A ${k.duration} A_SetUserVar("user_n", user_n + 1)\n\t\tloop\n\t}\n}`).join("\n");

const counts = () => [PCD.BEGINPRINT, PCD.PUSHNUMBER, S.st, PCD.PRINTSTRING,
  ...COUNTERS.flatMap((k) => [PCD.PUSHNUMBER, S[" "], PCD.PRINTSTRING, ...callFunc(GET_USER_VARIABLE, [k.tid, S.user_n]), PCD.PRINTNUMBER]), PCD.ENDLOG];

// [Doruk-Aksoy] Script 1: every counter logged, then again WINDOW tics later.
export const script1 = (at) => new AcsScript().emit(...counts(), PCD.DELAYDIRECT, WINDOW, ...counts(), PCD.TERMINATE).words(at);

export function buildSubTicPk3() {
  const m = new UdmfMap();
  m.room(0, 0, 512, 512, { heightfloor: 0, heightceiling: 256, texturefloor: "FLOOR4_8", textureceiling: "CEIL3_5", lightlevel: 192 },
    () => ({ side: { texturemiddle: "STARTAN2" } }));
  m.thing({ x: 64, y: 64, angle: 90, type: 1 });
  COUNTERS.forEach((k, i) => m.thing({ x: 128 + 48 * i, y: 256, angle: 0, type: 20700 + i, id: k.tid }));
  const behavior = acsScripts([{ code: script1, type: SCRIPT.CLOSED, number: 1 }], STRINGS);
  return pk3([{ name: "maps/MAP01.wad", data: wad(mapLumps("MAP01", m, { behavior })) }, { name: "decorate.txt", data: Buffer.from(DECORATE, "latin1") }]);
}

// [Doruk-Aksoy] The two count lines a log holds, each a list of COUNTERS' values.
export function readCounts(text) {
  return [...String(text).matchAll(/(?:^|\n)st((?: -?\d+){5})/g)].map((m) => m[1].trim().split(" ").map(Number));
}

// [Doruk-Aksoy] What is wrong with the counts: each counter's frames over the window against its exact rate.
export function timingFaults(lines) {
  if (lines.length < 2) return [`logged ${lines.length} count lines, not 2`];
  const [a, b] = lines;
  return COUNTERS.flatMap((k, i) => (b[i] - a[i] === k.runs ? [] : [`${k.name} (${k.duration}) ran ${b[i] - a[i]} frames in ${WINDOW} tics, not ${k.runs}`]));
}

export async function judgeLaunch(c, inst, label) {
  await cap.waitTics(c, 10);
  const heard = cap.listen(c);
  await cap.exec(c, "puke 1", { quietMs: 60 });
  await cap.waitTics(c, WINDOW + 10);
  heard.off();
  const faults = timingFaults(readCounts(heard.text()));
  return { line: faults.length ? `FAIL ${label}: ${faults.join("; ")}` : `PASS ${label}: over ${WINDOW} tics each counter ran its frames at the exact rate of its duration`, failed: faults.length ? 1 : 0 };
}

export const SIDES = [{ name: "vk", launchCvars: { ...MUTE } }];

runScenarioIfMain(import.meta.url, () => ({ name: "subtictiming", wad: buildSubTicPk3(), maps: ["MAP01"], sides: SIDES, judgeLaunch }), compareEachLaunch);
