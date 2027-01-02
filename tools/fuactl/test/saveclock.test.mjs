import test from "node:test";
import assert from "node:assert/strict";
import { buildSaveClockWad, judgeSaveClock, judgeLaunch, SIDES } from "../scenarios/saveclock.mjs";

test("the wad holds one map", () => {
  assert.equal(buildSaveClockWad().subarray(0, 4).toString("latin1"), "PWAD");
});

test("the clock is held on one side and left running in each way the loop counts tics", () => {
  assert.deepEqual(SIDES.map((s) => [s.launchCvars.cl_waitforsave, s.launchCvars.fua_gamethread, !!s.launchCvars.cl_capfps, !!s.frozenBefore]),
    [[1, 0, false, false], [0, 0, false, false], [0, 0, true, true], [0, 1, false, false]]);
});

test("a game that rushed ahead or stood still fails, as one that never saved does", () => {
  assert.equal(judgeSaveClock("x", { saved: true, tics: 71, ms: 2000 }).line, "PASS x: 71 tics in the 2.0 s from the save on, 1 ahead of real time");
  assert.equal(judgeSaveClock("x", { saved: true, tics: 103, ms: 2000 }).line, "FAIL x: 103 tics in the 2.0 s from the save on, 33 ahead of real time");
  assert.equal(judgeSaveClock("x", { saved: true, tics: 5, ms: 2000 }).line, "FAIL x: 5 tics in the 2.0 s from the save on, 65 behind real time");
  assert.match(judgeSaveClock("x", { saved: false, tics: 70, ms: 2000 }).line, /^FAIL x: the game was not saved/);
});

const run = async (side) => {
  const asked = [], tics = [200, 284], times = [1000, 3400];
  const r = await judgeLaunch({ rpc: async () => { asked.push("tic"); return { gametic: tics.shift() }; } }, {}, "MAP01 x", { side }, {
    waitTics: async (c, n) => asked.push(`wait ${n}`),
    exec: async (c, text) => { asked.push(text.split(" \"")[0]); return "game saved. (fuactl_saveclock.zds)"; },
    sleep: async () => asked.push("sleep"), now: () => times.shift(),
  });
  return { asked, line: r.line };
};

test("the tics are counted from before the save, after a held one where the side asks", async () => {
  const save = "save fuactl_saveclock.zds", measured = ["wait 140", "tic", save, "sleep", "tic"];
  assert.deepEqual(await run({}), { asked: measured, line: "PASS MAP01 x: 84 tics in the 2.4 s from the save on, 0 ahead of real time" });
  assert.deepEqual((await run({ frozenBefore: true })).asked, ["cl_waitforsave 1", save, "cl_waitforsave 0", ...measured]);
});
