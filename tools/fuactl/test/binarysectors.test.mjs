import { test } from "node:test";
import assert from "node:assert/strict";
import { CASES, RUN_TICS, HURTS, buildMaps, judgeRun, judgeLaunch } from "../scenarios/binarysectors.mjs";

const at = (health, leveltime = 50, map = "MAP01") => ({ map, leveltime, health });

test("the maps build in all three formats, and the run spans its least hurts", () => {
  assert.ok(buildMaps().length > 0);
  assert.equal(new Set(Object.values(CASES).map((c) => c.lumps)).size, 3);
  assert.equal(CASES.MAP01.special, 2123);
  assert.ok(Math.floor(RUN_TICS / 32) >= HURTS.min);
});

test("a run is held to its floor's hurt and its level", () => {
  assert.equal(judgeRun(CASES.MAP01, at(100), at(100, 150)), null);
  assert.match(judgeRun(CASES.MAP01, at(100), at(40, 150)), /took 60 health, not 0/);
  assert.match(judgeRun(CASES.MAP01, at(100), at(100, 5)), /the level ended/);
  assert.match(judgeRun(CASES.MAP01, at(100), at(100, 150, "MAP02")), /the level ended \(MAP01 to MAP02/);
  assert.equal(judgeRun(CASES.MAP04, at(100), at(85, 150)), null);
  assert.match(judgeRun(CASES.MAP04, at(100), at(40, 150)), /took 60 health, not 15 to 20/);
  assert.match(judgeRun(CASES.MAP02, at(100), { ...at(100, 150), health: undefined }), /took NaN health/);
});

test("the launch leaves god mode off and names its map's case", async () => {
  const sent = [];
  const states = [at(100, 50, "MAP05"), at(85, 150, "MAP05")];
  const deps = { exec: async (c, t) => { sent.push(t); return "Degreelessness Mode ON"; }, waitTics: async () => {}, state: async () => states.shift() };
  const r = await judgeLaunch({}, {}, "MAP05 vk", deps);
  assert.equal(r.failed, 0, r.line);
  assert.deepEqual(sent, ["god", "god"]);
  states.push(at(100, 50), at(80, 150));
  const bad = await judgeLaunch({}, {}, "MAP01 vk", { ...deps, exec: async () => "Degreelessness Mode OFF" });
  assert.equal(bad.failed, 1);
  assert.match(bad.line, /FAIL MAP01 vk: Hexen format 0x84b/);
});
