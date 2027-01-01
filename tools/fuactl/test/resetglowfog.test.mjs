// [MGOOOOOO] resetglowfog's readings and what they are held to.
import test from "node:test";
import assert from "node:assert/strict";
import { CASES, readings, judgeReadings } from "../scenarios/resetglowfog.mjs";

const rowsWith = (key) => CASES.map((c, i) => ({ i: i + 1, [c.read]: c[key] }));

test("sectors are read by number, and one the engine left out reads nothing", () => {
  assert.deepEqual(readings(rowsWith("start").reverse()), CASES.map((c) => c.start));
  assert.deepEqual(readings(null), CASES.map(() => "nothing"));
});

test("a reset has to bring the map's own glow and fog back", () => {
  assert.deepEqual(judgeReadings(readings(rowsWith("start")), "start", "after the reset"), []);
  const kept = judgeReadings(readings(rowsWith("changed")), "start", "after the reset");
  assert.equal(kept.length, CASES.length);
  assert.equal(kept[0], "after the reset, a plain sector's floor glow reads 16711680,64,0,0, not 0,0,0,0");
});
