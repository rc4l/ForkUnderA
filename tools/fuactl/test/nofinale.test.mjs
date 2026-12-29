import { test } from "node:test";
import assert from "node:assert/strict";
import { buildNoFinalePk3, CASES, changeTo, eventScript, judgeChange, MAPINFO, MAPS, NOFINALE, NOINTERMISSION, screenOf, TARGETS } from "../scenarios/nofinale.mjs";
import { parseFinale } from "../scenarios/id24xfinale.mjs";
import { PCD } from "../src/acs.mjs";

test("a report reads as the stats, a text, an ending or a level", () => {
  assert.equal(screenOf(parseFinale("finale gamestate 1 map MAP01\nfinale none")), "stats");
  assert.equal(screenOf(parseFinale('finale gamestate 2 map MAP01\nfinale screen IntermissionScreenText tic 3 background "SLIME16"')), "text");
  assert.equal(screenOf(parseFinale('finale gamestate 2 map MAP01\nfinale screen IntermissionScreenCast tic 3 background "BOSSBACK"')), "ending");
  assert.equal(screenOf(parseFinale("finale gamestate 0 map ZXSIDE\nfinale none")), null);
});

test("a change is judged by its screens in order and the map it ended on", () => {
  const k = { what: "w", want: ["stats", "text"], to: "ZXSIDE" };
  assert.deepEqual(judgeChange(k, { shown: ["stats", "text"], map: "ZXSIDE" }), []);
  assert.deepEqual(judgeChange(k, { shown: [], map: "MAP01" }), ["w: showed nothing, not stats, text", "w: ended on MAP01, not ZXSIDE"]);
  assert.deepEqual(judgeChange({ what: "w", want: [], to: "ZXSIDE" }, { shown: ["text"], map: "ZXSIDE" }), ["w: showed text, not nothing"]);
  assert.deepEqual(judgeChange({ what: "w", want: ["ending"], to: null }, { shown: ["ending"], map: "MAP01" }), []);
});

test("a change names its script and flags, and every flagged one has the same change without the flag", () => {
  assert.equal(changeTo("ZXSIDE", NOINTERMISSION | NOFINALE), "puke 10 1073741840");
  assert.equal(changeTo("", 0), `puke ${10 + TARGETS.indexOf("")} 0`);
  const runs = CASES.map((k) => `${k.from} ${!!k.hold} ${k.run}`);
  for (const k of CASES.filter((k) => k.from && Number(k.run.split(" ")[2]) & NOFINALE))
    assert.ok(runs.includes(`${k.from} ${!!k.hold} ${k.run.replace(/\d+$/, (n) => Number(n) & ~NOFINALE)}`), k.what);
});

test("the event script jumps inside its own code wherever it lies", () => {
  const at = 40, words = eventScript()(at);
  assert.equal((words[words.indexOf(PCD.IFNOTGOTO) + 1] - 8) / 4 - at, words.length - 1);
  assert.equal(words.at(-1), PCD.TERMINATE);
});

test("the pk3 holds each map, and MAPINFO leaves the campaign's own maps alone", () => {
  const data = buildNoFinalePk3();
  for (const name of MAPS) assert.ok(data.includes(Buffer.from(`maps/${name}.wad`)), name);
  assert.doesNotMatch(MAPINFO, /map MAP0/);
});
