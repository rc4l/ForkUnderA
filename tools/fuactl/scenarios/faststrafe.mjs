// [Doruk-Aksoy] A_FastChase's strafe count (features/actor-layout's rare-field block): exit 0 when a strafing monster's FastChaseStrafeCount reads 3, 2, 1, 0
// through each strafe, a monster held mid-strafe keeps its count through a savegame, and its strafes after the load still read whole.
//
// usage:  node scenarios/faststrafe.mjs
import { UdmfMap, wad, mapLumps, pk3 } from "../src/udmf.mjs";
import { acsScripts, callFunc, ACSF, PCD, SCRIPT } from "../src/acs.mjs";
import { runScenarioIfMain, compareEachLaunch, MUTE } from "../src/template.mjs";
import * as cap from "../src/capture.mjs";
import { stepValues } from "./acshandles.mjs";

const ROOM = { heightfloor: 0, heightceiling: 256, texturefloor: "FLOOR4_8", textureceiling: "CEIL3_5", lightlevel: 192 };
export const STRAFER = "ZxStrafer";
export const ED = 15291;
export const TID = 5;
export const STRINGS = ["s1", " ", "user_sum", "user_hits", "user_now", "user_hold"];
const S = Object.fromEntries(STRINGS.map((s, i) => [s, i]));
// [Doruk-Aksoy] The count a strafe starts at (p_enemy.cpp's "strafe time"), which reads 3, 2, 1 and 0 over its tics.
export const STRAFE_TICS = 3;
export const STRAFE_SUM = STRAFE_TICS * (STRAFE_TICS + 1) / 2;

// [Doruk-Aksoy] Each tic after A_FastChase it adds its count to user_sum, counts the strafes begun in user_hits, keeps the count in user_now, and with user_hold set parks at a strafe's start, still reading its count each tic.
export const DECORATE = `actor ${STRAFER} ${ED}\n{\n  Monster\n  +LOOKALLAROUND\n  Health 1000\n  Radius 16\n  Height 56\n  Speed 8\n  var int user_sum;\n  var int user_hits;\n  var int user_now;\n  var int user_hold;\n  states\n  {\n  Spawn:\n    POSS A 1 A_Look\n    loop\n  See:\n    POSS A 1 A_FastChase\n    POSS A 0 A_SetUserVar("user_sum", user_sum + FastChaseStrafeCount)\n    POSS A 0 A_SetUserVar("user_hits", user_hits + (FastChaseStrafeCount == ${STRAFE_TICS}))\n    POSS A 0 A_SetUserVar("user_now", FastChaseStrafeCount)\n    POSS A 0 A_JumpIf(user_hold && FastChaseStrafeCount == ${STRAFE_TICS}, "Hold")\n    loop\n  Hold:\n    POSS A 1 A_SetUserVar("user_now", FastChaseStrafeCount)\n    POSS A 0 A_JumpIf(user_hold == 0, "See")\n    loop\n  }\n}\n`;

const user = (name) => callFunc(ACSF.GetUserVariable, [TID, S[name]]);
const hold = (on) => [...callFunc(ACSF.SetUserVariable, [TID, S.user_hold, on]), PCD.DROP, PCD.TERMINATE];
// [Doruk-Aksoy] Script 1 logs the sum, the strafes and the count now; scripts 2 and 3 hold and release the monster.
export const SCRIPTS = {
  1: [PCD.BEGINPRINT, PCD.PUSHNUMBER, S.s1, PCD.PRINTSTRING,
    ...["user_sum", "user_hits", "user_now"].flatMap((v) => [PCD.PUSHNUMBER, S[" "], PCD.PRINTSTRING, ...user(v), PCD.PRINTNUMBER]), PCD.ENDLOG, PCD.TERMINATE],
  2: hold(1),
  3: hold(0),
};

export function buildFastStrafePk3() {
  const m = new UdmfMap();
  m.room(0, 0, 768, 768, ROOM, () => ({ side: { texturemiddle: "STARTAN2" } }));
  m.thing({ x: 384, y: 128, angle: 90, type: 1 });
  m.thing({ x: 384, y: 320, angle: 270, type: ED, id: TID });
  const scripts = Object.entries(SCRIPTS).map(([number, code]) => ({ code, type: SCRIPT.CLOSED, number: Number(number) }));
  return pk3([{ name: "maps/MAP01.wad", data: wad(mapLumps("MAP01", m, { behavior: acsScripts(scripts, STRINGS) })) },
    { name: "decorate.txt", data: DECORATE }]);
}

// [Doruk-Aksoy] What user_sum holds after `hits` strafes, the last one at count `now`, whose reads below it are still to come.
export const wholeSum = (hits, now) => hits * STRAFE_SUM - now * (now - 1) / 2;

// [Doruk-Aksoy] What is wrong with one of script 1's logs, taken `when`; `held` asks for a monster parked at a strafe's start.
export function judgeLog(v, when, { held = false, minHits = 1 } = {}) {
  const [sum, hits, now] = v;
  const faults = [];
  if (!(hits >= minHits)) faults.push(`${when} the monster strafed ${hits} times, not at least ${minHits}`);
  if (sum !== wholeSum(hits, now)) faults.push(`${when} its counts summed ${sum} over ${hits} strafes at count ${now}, not ${wholeSum(hits, now)}`);
  if (held && now !== STRAFE_TICS) faults.push(`${when} the held monster's count is ${now}, not ${STRAFE_TICS}`);
  return faults;
}

// [Doruk-Aksoy] What is wrong with every step's log: strafing, held, after the load, and strafing again after the release.
export function judgeFastStrafe(steps) {
  const faults = [];
  const read = (key) => stepValues({ s1: steps[key] }, "s1", faults);
  const first = read("free");
  faults.push(...judgeLog(first, "while it chased"));
  const held = read("held");
  faults.push(...judgeLog(held, "once held", { held: true }));
  const loaded = read("loaded");
  faults.push(...judgeLog(loaded, "after the load", { held: true }));
  if (loaded.length && held.length && (loaded[0] !== held[0] || loaded[1] !== held[1])) faults.push(`the load read ${loaded[0]} over ${loaded[1]} strafes, not the saved ${held[0]} over ${held[1]}`);
  const again = read("released");
  faults.push(...judgeLog(again, "after the release", { minHits: (loaded[1] || 0) + 1 }));
  return faults;
}

export const SIDES = [{ name: "vk", launchCvars: { ...MUTE, sv_nomonsters: 0 } }];

export async function judgeLaunch(c, inst, label) {
  const exec = (text) => cap.exec(c, text, { quietMs: 400 });
  await cap.waitTics(c, 140);
  const steps = { free: await exec("puke 1") };
  await exec("puke 2");
  await cap.waitTics(c, 105);
  steps.held = await exec("puke 1");
  await exec("save fuactl_faststrafe.zds");
  await cap.waitTics(c, 10);
  await exec("load fuactl_faststrafe.zds");
  await cap.waitInLevel(c);
  await cap.waitTics(c, 5);
  steps.loaded = await exec("puke 1");
  await exec("puke 3");
  await cap.waitTics(c, 140);
  steps.released = await exec("puke 1");
  const faults = judgeFastStrafe(steps);
  return { line: faults.length ? `FAIL ${label}: ${faults.join("; ")}` : `PASS ${label}: each strafe read 3 2 1 0, and a monster held mid-strafe kept its count through a savegame and strafed whole after`, failed: faults.length ? 1 : 0 };
}

runScenarioIfMain(import.meta.url, () => ({ name: "faststrafe", wad: buildFastStrafePk3(), maps: ["MAP01"], sides: SIDES, judgeLaunch }), compareEachLaunch);
