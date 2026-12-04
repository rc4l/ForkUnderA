import { test } from "node:test";
import assert from "node:assert/strict";
import { CHECKS, MORPH, RESTORED, FN, STRINGS, S, judgeChecks, buildScripts, buildPlayerFieldsPk3 } from "../scenarios/acsplayerfields.mjs";
import { PCD } from "../src/acs.mjs";

test("the log passes with every check's answer and names each wrong one", () => {
  const log = `p1 ${CHECKS.map((c) => c.want).join(" ")}`;
  assert.deepEqual(judgeChecks(log, "p1", CHECKS), []);
  const wrong = `p1 ${CHECKS.map((c, i) => (i === 0 ? 99 : c.want)).join(" ")}`;
  assert.deepEqual(judgeChecks(wrong, "p1", CHECKS), [`${CHECKS[0].what} read 99, not ${CHECKS[0].want}`]);
  assert.match(judgeChecks("Unknown function", "p5", RESTORED).join(), /p5 logged nothing/);
});

test("the functions and p-codes sit at the engine's numbers", () => {
  assert.deepEqual([FN.HandlePlayer, FN.HandleMatches, FN.GetField, FN.SetField], [24025, 24026, 24030, 24031]);
  assert.deepEqual([PCD.MORPHACTOR, PCD.UNMORPHACTOR], [345, 346]);
  assert.ok(MORPH[0].words.at(-1) === PCD.MORPHACTOR && MORPH.at(-1).words.at(-1) === PCD.UNMORPHACTOR);
});

test("every string a script names is in the string table once", () => {
  assert.equal(new Set(STRINGS).size, STRINGS.length);
  assert.equal(S.ZxMorphPlayer, STRINGS.indexOf("ZxMorphPlayer"));
});

test("the scripts and the pk3 carry the checks, the pawn's spawn and both DECORATE classes", () => {
  assert.deepEqual(buildScripts().map((s) => s.number), [9, 1, 2, 3, 5]);
  const text = buildPlayerFieldsPk3().toString("latin1");
  assert.ok(text.includes("maps/MAP01.wad") && text.includes("decorate.txt"));
});

test("a name missing from the string table throws instead of naming string 0", () => {
  assert.throws(() => S.NoSuchField, /"NoSuchField" is not in STRINGS/);
});
