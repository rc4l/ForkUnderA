// [MGOOOOOO] windwater's judge.
import test from "node:test";
import assert from "node:assert/strict";
import { judgeWindWater } from "../scenarios/windwater.mjs";

test("the wind has to move the imp, and the engine to live", () => {
  assert.equal(judgeWindWater("x", { alive: true, from: 100, to: 160 }).line, "PASS x: the wind moved the wading imp 60.0 units");
  assert.match(judgeWindWater("x", { alive: true, from: 100, to: 104 }).line, /^FAIL x: the wind moved the imp 4\.0 units, not 16 or more/);
  assert.match(judgeWindWater("x", { alive: false, from: 100, to: 160 }).line, /the engine died/);
  assert.match(judgeWindWater("x", { alive: true, from: null, to: 160 }).line, /no imp to read/);
});
