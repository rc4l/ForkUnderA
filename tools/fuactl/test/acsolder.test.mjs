import { test } from "node:test";
import assert from "node:assert/strict";
import { CHECKS, STRINGS, judgeLog, buildPk3, buildScript, buildWarpScript, UZDOOM_CHAIN, MAPINFO, DECORATE } from "../scenarios/acsolder.mjs";
import { PCD } from "../src/acs.mjs";

// [Doruk-Aksoy] A log holding every line acsolder's scripts print, each value UZDoom's unless replaced.
const logOf = ({ values = CHECKS.map((c) => c.want), pn = "MAP01 MAP02 MAP03", dmg = "90 100", inv = "2 60 100", na = "0 0",
  warp = "1 316 464 8 16384 1 36 1 340 400 8 1 77" } = {}) =>
  `older ${values.join(" ")}\npn ${pn}\ndmg ${dmg}\ninv ${inv}\nna ${na}\nwarp ${warp}\n`;

test("the log passes with UZDoom's answers", () => {
  assert.deepEqual(judgeLog(logOf()), []);
});

test("each wrong value is named", () => {
  const values = CHECKS.map((c) => c.want);
  values[4] = 25;
  assert.match(judgeLog(logOf({ values })).join(), /Sin\(1\) is 25, not 6/);
  assert.match(judgeLog(logOf({ pn: "MAP01" })).join(), /PrintName logged "MAP01", not "MAP01 MAP02 MAP03"/);
  assert.match(judgeLog(logOf({ dmg: "93 97" })).join(), /logged 93 97, not 90 100/);
  assert.match(judgeLog(logOf({ inv: "0 100 0" })).join(), /logged 0 100 0, not 2 60 100/);
  assert.match(judgeLog(logOf({ warp: "1 364 384 8 0 0 8 1 300 400 0 1 50" })).join(), /script 10 \(Warp/);
});

test("a missing line or a short one is a fault, not a pass", () => {
  assert.match(judgeLog("nothing").join(), /script 1 logged no checks/);
  assert.match(judgeLog(`older 1 2\n`).join(), new RegExp(`logged 2 values, not ${CHECKS.length}`));
  assert.match(judgeLog(logOf().replace(/na .*\n/, "")).join(), /script 9 .* logged nothing/);
});

test("the pk3 holds the map, MAPINFO's compat flags and the test actors, and UZDoom runs every script", () => {
  assert.ok(buildPk3().length > 1000);
  assert.match(MAPINFO, /compat_scriptwait = 1/);
  assert.match(MAPINFO, /compat_noacsargcheck = 1/);
  assert.match(DECORATE, /\+INVENTORY\.UNCLEARABLE/);
  assert.match(DECORATE, /Jumped:/);
  for (const n of [1, 3, 4, 9, 10]) assert.match(UZDOOM_CHAIN, new RegExp(`puke ${n};`));
  assert.equal(buildScript().at(-1), PCD.TERMINATE);
  assert.equal(buildWarpScript().at(-1), PCD.TERMINATE);
  assert.equal(new Set(STRINGS).size, STRINGS.length);
});
