// [Doruk-Aksoy] UZDoom's LSPEC5EX at ours, 385, and LSPEC5EXRESULT at its 382, the action special a whole word: exit 0 when 385 runs a special,
// 382 hands back a special's value and answers 0 for one past 255 we lack, and 381 runs Zandronum's GetTeamPlayerCount, or UZDoom's
// LSPEC5EX when a special past 255 follows it: a script that stops a slow lift with UZDoom's Floor_Stop goes on and finds it stopped.
//
// usage:  node scenarios/acslspec5ex.mjs
import { UdmfMap, wad, mapLumps } from "../src/udmf.mjs";
import { acsScripts, PCD, SCRIPT } from "../src/acs.mjs";
import { runScenarioIfMain, compareEachLaunch } from "../src/template.mjs";
import * as cap from "../src/capture.mjs";

export const STRINGS = ["lspec teams ", " result ", " past ", "always", "lift stopped"];
const S = { teams: 0, result: 1, past: 2, always: 3, stopped: 4 };
// [Doruk-Aksoy] The specials the checks call: ACS_ExecuteWithResult (84), ACS_ExecuteAlways (226), and one past 255 none of ours answers.
export const SPECIAL = { executeWithResult: 84, executeAlways: 226, past: 300, lower: 20, floorStop: 275 };
export const LIFT_TAG = 7;
export const RESULT = 7;
// [Doruk-Aksoy] Zandronum's 381 takes its team and leaves nothing (its sp-- drops the count it wrote), so a value pushed before the team is still on top.
export const MARKER = 42;
const five = (...args) => [0, 1, 2, 3, 4].flatMap((i) => [PCD.PUSHNUMBER, args[i] ?? 0]);

// [Doruk-Aksoy] Script 1: 381 on team 0 above a marker, ACS_ExecuteWithResult(2) and the special past 255 by 382, logged; then ACS_ExecuteAlways(3) by 385.
export const SCRIPT_CHECKS = [PCD.BEGINPRINT,
  PCD.PUSHNUMBER, S.teams, PCD.PRINTSTRING, PCD.PUSHNUMBER, MARKER, PCD.PUSHNUMBER, 0, PCD.GETTEAMPLAYERCOUNT, PCD.PRINTNUMBER,
  PCD.PUSHNUMBER, S.result, PCD.PRINTSTRING, ...five(2), PCD.LSPEC5EXRESULT, SPECIAL.executeWithResult, PCD.PRINTNUMBER,
  PCD.PUSHNUMBER, S.past, PCD.PRINTSTRING, ...five(1), PCD.LSPEC5EXRESULT, SPECIAL.past, PCD.PRINTNUMBER,
  PCD.ENDLOG, ...five(3), PCD.FUA_LSPEC5EX, SPECIAL.executeAlways, PCD.TERMINATE];
// [Doruk-Aksoy] Script 4: a lift lowered a unit a tic would take 400 tics, so the log comes at once only when 381 ran Floor_Stop (275) and the script went on.
export const SCRIPT_STOP = [PCD.PUSHNUMBER, LIFT_TAG, PCD.PUSHNUMBER, 8, PCD.PUSHNUMBER, 400, PCD.LSPEC3, SPECIAL.lower, PCD.DELAYDIRECT, 2,
  ...five(LIFT_TAG), PCD.GETTEAMPLAYERCOUNT, SPECIAL.floorStop, PCD.TAGWAITDIRECT, LIFT_TAG,
  PCD.BEGINPRINT, PCD.PUSHNUMBER, S.stopped, PCD.PRINTSTRING, PCD.ENDLOG, PCD.TERMINATE];
export const SCRIPT_RESULT = [PCD.PUSHNUMBER, RESULT, PCD.SETRESULTVALUE, PCD.TERMINATE];
export const SCRIPT_ALWAYS = [PCD.BEGINPRINT, PCD.PUSHNUMBER, S.always, PCD.PRINTSTRING, PCD.ENDLOG, PCD.TERMINATE];

export function buildLspecWad() {
  const m = new UdmfMap();
  m.room(0, 0, 512, 512, { heightfloor: 0, heightceiling: 128, texturefloor: "FLOOR4_8", textureceiling: "CEIL3_5", lightlevel: 192 }, () => ({ side: { texturemiddle: "STARTAN2" } }));
  m.room(1024, 0, 1280, 512, { heightfloor: 0, heightceiling: 128, texturefloor: "FLOOR4_8", textureceiling: "CEIL3_5", lightlevel: 192, id: LIFT_TAG }, () => ({ side: { texturemiddle: "STARTAN2" } }));
  m.thing({ x: 64, y: 256, angle: 0, type: 1 });
  const scripts = [[1, SCRIPT_CHECKS], [2, SCRIPT_RESULT], [3, SCRIPT_ALWAYS], [4, SCRIPT_STOP]].map(([number, code]) => ({ code, type: SCRIPT.CLOSED, number }));
  return wad(mapLumps("MAP01", m, { behavior: acsScripts(scripts, STRINGS) }));
}

// [Doruk-Aksoy] What is wrong with script 1's log: the marker 381 leaves on top, the result script's value, 0 past 255, and the special 385 ran.
export function judgeLog(log) {
  const m = /lspec teams (-?\d+) result (-?\d+) past (-?\d+)/.exec(String(log));
  if (!m) return [`script 1 logged nothing (${String(log).trim().slice(0, 160)})`];
  const [teams, result, past] = m.slice(1).map(Number);
  const faults = [];
  if (teams !== MARKER) faults.push(`GetTeamPlayerCount (381) left ${teams} on top, not the marker ${MARKER}`);
  if (result !== RESULT) faults.push(`LSPEC5EXRESULT (382) gave ${result}, not script 2's ${RESULT}`);
  if (past !== 0) faults.push(`LSPEC5EXRESULT of special ${SPECIAL.past} gave ${past}, not 0`);
  if (!/always/.test(String(log))) faults.push("LSPEC5EX (385) never ran ACS_ExecuteAlways");
  return faults;
}

// [Doruk-Aksoy] What is wrong with script 4's log: nothing in it means 381 ran as GetTeamPlayerCount and the special's number as p-codes.
export const judgeStop = (log) => /lift stopped/.test(String(log)) ? [] : ["UZDoom's Floor_Stop (381, 275) did not stop the lift, or ended its script"];

export async function judgeLaunch(c, inst, label) {
  await cap.waitTics(c, 10);
  const faults = judgeLog(await cap.exec(c, "puke 1", { quietMs: 400 })).concat(judgeStop(await cap.exec(c, "puke 4", { quietMs: 1200 })));
  return { line: faults.length ? `FAIL ${label}: ${faults.join("; ")}` : `PASS ${label}: 385 runs a special, 382 hands back its value and 0 past 255, and 381 takes one value as Zandronum's GetTeamPlayerCount and runs Floor_Stop as UZDoom's LSPEC5EX`, failed: faults.length ? 1 : 0 };
}

export const SIDES = [{ name: "vk" }];

runScenarioIfMain(import.meta.url, () => ({ name: "acslspec5ex", wad: buildLspecWad(), maps: ["MAP01"], sides: SIDES, judgeLaunch }), compareEachLaunch);
