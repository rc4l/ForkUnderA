import { test } from "node:test";
import assert from "node:assert/strict";
import { SPECIAL, RESULT, MARKER, SCRIPT_CHECKS, SCRIPT_RESULT, SCRIPT_ALWAYS, SCRIPT_STOP, buildLspecWad, judgeLog, judgeStop } from "../scenarios/acslspec5ex.mjs";
import { PCD } from "../src/acs.mjs";

test("script 1 calls each p-code with its special as the next word", () => {
  const after = (code) => SCRIPT_CHECKS[SCRIPT_CHECKS.indexOf(code) + 1];
  assert.equal(after(PCD.LSPEC5EXRESULT), SPECIAL.executeWithResult);
  assert.equal(SCRIPT_CHECKS[SCRIPT_CHECKS.lastIndexOf(PCD.LSPEC5EXRESULT) + 1], SPECIAL.past);
  assert.equal(after(PCD.FUA_LSPEC5EX), SPECIAL.executeAlways);
  assert.ok(SCRIPT_CHECKS.includes(PCD.GETTEAMPLAYERCOUNT));
  assert.ok(SCRIPT_RESULT.includes(RESULT) && SCRIPT_ALWAYS.includes(PCD.ENDLOG));
  assert.equal(SCRIPT_STOP[SCRIPT_STOP.indexOf(PCD.GETTEAMPLAYERCOUNT) + 1], SPECIAL.floorStop);
  assert.ok(buildLspecWad().length > 0);
});

test("the log is judged check by check", () => {
  assert.deepEqual(judgeLog(`lspec teams ${MARKER} result ${RESULT} past 0\nalways`), []);
  assert.match(judgeLog("").join(), /script 1 logged nothing/);
  const bad = judgeLog("lspec teams 2 result 0 past 5").join();
  assert.match(bad, /GetTeamPlayerCount \(381\) left 2 on top, not the marker 42/);
  assert.match(bad, /LSPEC5EXRESULT \(382\) gave 0, not script 2's 7/);
  assert.match(bad, /special 300 gave 5, not 0/);
  assert.match(bad, /LSPEC5EX \(385\) never ran ACS_ExecuteAlways/);
});

test("the lift's script must go on past UZDoom's 381", () => {
  assert.deepEqual(judgeStop("lift stopped"), []);
  assert.match(judgeStop("").join(), /did not stop the lift/);
});
