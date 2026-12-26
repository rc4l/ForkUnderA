import { test } from "node:test";
import assert from "node:assert/strict";
import { CASES, FLIP } from "../scenarios/reversegravitybody.mjs";

test("every case that runs words gets its scripts, and the last leaves the player dead", () => {
  assert.equal(FLIP.scripts.length, Object.values(CASES).flat().filter((s) => s.run).length);
  assert.equal(Object.keys(CASES).at(-1), "killed while sliding");
});

test("both maps build with every string their words name", () => {
  for (const mirrored of [false, true]) assert.ok(FLIP.behavior(mirrored).length > 0);
});

const readings = (over = {}) => Object.fromEntries(Object.keys(CASES).map((name) => [name, over[name] ?? [["damage", 10, undefined]]]));

test("a case that reads otherwise is named with both readings", () => {
  const bad = FLIP.judge(readings(), readings({ "a tall hit height, shots": [["damage", 12.5, undefined]] })).filter((j) => j.off.length);
  assert.deepEqual(bad, [{ name: "a tall hit height, shots", off: ["damage 10 upright, 12.5 reversed"] }]);
});
