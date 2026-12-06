import { test } from "node:test";
import assert from "node:assert/strict";
import { CHECKS, READS, SAVED, STRINGS, TARGETS, DECORATE, judgeLog, buildPk3, buildScript, buildSavedScript, probeWords, APROP_FUA_HitSides } from "../scenarios/hitsides.mjs";
import { PCD } from "../src/acs.mjs";

// [MGOOOOOO] A log holding both scripts' lines, each value the expected one unless replaced.
const logOf = ({ values = CHECKS.map((c) => c.want), saved = SAVED.map((s) => s.want) } = {}) => `hitsides ${values.join(" ")}\nsaved ${saved.join(" ")}\n`;

test("the log passes with the expected answers", () => {
  assert.deepEqual(judgeLog(logOf()), []);
});

test("each wrong value is named", () => {
  const values = CHECKS.map((c) => c.want);
  const octagonMiss = CHECKS.findIndex((c) => c.what.startsWith("an octagon hitscanned past its centre at 80"));
  values[octagonMiss] = 993;
  values[0] = 8;
  const faults = judgeLog(logOf({ values })).join();
  assert.match(faults, /an octagon hitscanned past its centre at 80 on the diagonal, health is 993, not 1000/);
  assert.match(faults, /APROP_FUA_HitSides of a box is 8, not 4/);
  assert.match(judgeLog(logOf({ saved: [8, 4, 4] })).join(), /side count after a savegame is 4, not 8/);
});

test("a missing line or a short one is a fault, not a pass", () => {
  assert.match(judgeLog("nothing").join(), /script 1 logged no checks/);
  assert.match(judgeLog("hitsides 1 2\n").join(), new RegExp(`logged 2 values, not ${CHECKS.length}`));
  assert.match(judgeLog(logOf().replace(/saved .*\n/, "")).join(), /script 2 .* logged nothing/);
});

test("every probe pairs a box with a shape that answers differently somewhere", () => {
  // [MGOOOOOO] Without a probe where the box is hit and the octagon missed, the scenario could pass on an engine with no hit shapes.
  const shots = TARGETS.filter((t) => t.probe === "shot" && t.offset === 80 && !("setTo" in t));
  assert.ok(shots.some((t) => t.cls === "ZxBox" && t.want < 1000));
  assert.ok(shots.some((t) => t.cls === "ZxOct" && t.want === 1000));
  for (const probe of ["top", "ball", "blast"]) assert.ok(new Set(TARGETS.filter((t) => t.probe === probe).map((t) => t.want)).size > 1, probe);
});

test("the pk3 holds the map and every class, each target has its own tid and lane, and the scripts end", () => {
  assert.ok(buildPk3().length > 1000);
  for (const cls of ["ZxBox", "ZxOct", "ZxPoly12", "ZxOctHit", "ZxOctOdd", "ZxPolyMax", "ZxDecoFlip", "ZxSpot", "ZxBall", "ZxWideBall", "ZxBomb", "ZxBombOld", "ZxPuff"])
    assert.match(DECORATE, new RegExp(`Actor ${cls}\\b`));
  assert.match(DECORATE, /fua_HitSides 8/);
  assert.match(DECORATE, /A_SetHitSize\(-1, -1, 8\)/);
  assert.equal(new Set(TARGETS.map((t) => t.tid)).size, TARGETS.length);
  assert.equal(new Set(TARGETS.map((t) => t.at.join())).size, TARGETS.length);
  assert.equal(buildScript().at(-1), PCD.TERMINATE);
  assert.equal(buildSavedScript().at(-1), PCD.TERMINATE);
  assert.equal(new Set(STRINGS).size, STRINGS.length);
  assert.equal(APROP_FUA_HitSides, 62);
  assert.equal(READS.length + TARGETS.filter((t) => t.probe !== "read").length, CHECKS.length);
  assert.deepEqual(probeWords(TARGETS.find((t) => t.probe === "read"), 0), []);
});
