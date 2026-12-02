import { test } from "node:test";
import assert from "node:assert/strict";
import { CHECKS, STRINGS, WALLS, judgeLog, buildPk3, buildScript, buildSavedScript, DECORATE, UZDOOM_CHAIN, APROP_FUA_ThruBits } from "../scenarios/thrubits.mjs";
import { PCD } from "../src/acs.mjs";

// [Doruk-Aksoy] A log holding both scripts' lines, each value ours unless replaced.
const logOf = ({ values = CHECKS.map((c) => c.want), saved = "-2147483647" } = {}) => `thru ${values.join(" ")}\nsaved ${saved}\n`;

test("the log passes with our answers, and UZDoom's with its own where the ACS property is unknown", () => {
  assert.deepEqual(judgeLog(logOf()), []);
  const uz = CHECKS.map((c) => ("uzdoom" in c ? c.uzdoom : c.want));
  assert.deepEqual(judgeLog(`thru ${uz.join(" ")}\n`, "uzdoom"), []);
  assert.match(judgeLog(`thru ${uz.join(" ")}\nsaved 0\n`).join(), /APROP_FUA_ThruBits of a group-1 wall is 0, not 1/);
});

test("each wrong value is named", () => {
  const values = CHECKS.map((c) => c.want);
  values[0] = 0;
  values[6] = 0;
  values[11] = 86;
  const faults = judgeLog(logOf({ values })).join();
  assert.match(faults, /spawned into an ALLOWTHRUBITS group-1 wall is 0, not 1/);
  assert.match(faults, /wall in no group, height is 0, not 56/);
  assert.match(faults, /without ALLOWTHRUFLAGS, health is 86, not 93/);
  assert.match(judgeLog(logOf({ saved: "1" })).join(), /after a savegame are 1, not -2147483647/);
});

test("a missing line or a short one is a fault, not a pass", () => {
  assert.match(judgeLog("nothing").join(), /script 1 logged no checks/);
  assert.match(judgeLog("thru 1 2\n").join(), new RegExp(`logged 2 values, not ${CHECKS.length}`));
  assert.match(judgeLog(logOf().replace(/saved .*\n/, "")).join(), /script 2 .* logged nothing/);
  assert.deepEqual(judgeLog(`thru ${CHECKS.map((c) => c.uzdoom ?? c.want).join(" ")}\n`, "uzdoom"), []);
});

test("the pk3 holds the map and every class, each wall has its own tid, and the scripts end", () => {
  assert.ok(buildPk3().length > 1000);
  for (const cls of ["ZxWallAllow", "ZxWallBit1", "ZxWallBit2", "ZxMoverAllow", "ZxStomper", "ZxBall", "ZxPuffThru", "ZxPuffNoFlags", "ZxRailer", "ZxReader"]) assert.match(DECORATE, new RegExp(`Actor ${cls}\\b`));
  assert.match(DECORATE, /\+ALLOWTHRUFLAGS/);
  assert.match(DECORATE, /-ALLOWTHRUFLAGS/);
  assert.equal(new Set(WALLS.map((w) => w.tid)).size, WALLS.length);
  assert.equal(buildScript().at(-1), PCD.TERMINATE);
  assert.equal(buildSavedScript().at(-1), PCD.TERMINATE);
  assert.equal(new Set(STRINGS).size, STRINGS.length);
  assert.equal(APROP_FUA_ThruBits, 56);
  assert.match(UZDOOM_CHAIN, /puke 1;/);
});
