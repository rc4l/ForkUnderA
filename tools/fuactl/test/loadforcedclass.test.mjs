import { test } from "node:test";
import assert from "node:assert/strict";
import { buildForcedClassPk3, compareForcedClass, judgeLoaded, CLASSES, LEFT, START, STOOD_WITHIN } from "../scenarios/loadforcedclass.mjs";

test("the game is saved away from the start, with more than one class to pick from", () => {
  assert.ok(CLASSES.length > 1);
  assert.ok(Math.hypot(LEFT.x - START.x, LEFT.y - START.y) > STOOD_WITHIN);
  assert.ok(buildForcedClassPk3().length > 0);
});

test("a player back where they saved passes, one elsewhere or an engine gone fails", () => {
  assert.deepEqual(judgeLoaded({ x: LEFT.x + STOOD_WITHIN, y: LEFT.y }, LEFT), []);
  assert.deepEqual(judgeLoaded({ x: LEFT.x + 30, y: LEFT.y + 40 }, LEFT), ["the player stands 50.0 units from where the game was saved"]);
  assert.deepEqual(judgeLoaded(null, LEFT), ["the engine never came up in the saved level"]);
});

// [Doruk-Aksoy] Engines that save at LEFT, the second of which crashes on the load when told to.
const engines = (crash) => {
  const launches = [], stopped = [];
  return { launches, stopped, deps: {
    launch: async (o) => { launches.push(o); return launches.length; },
    stop: async (i) => { stopped.push(i); },
    connect: async () => ({ rpc: async () => LEFT, close() {} }),
    waitInLevel: async () => { if (crash && launches.length === 2) throw new Error("gone"); },
    waitTics: async () => {}, exec: async () => "",
  } };
};

test("the save loads in a second engine with no level of its own, and a crash there is a failure", async () => {
  const good = engines(false);
  assert.equal((await compareForcedClass({}, good.deps)).failed, 0);
  assert.equal(good.launches[0].map, "MAP01");
  assert.equal(good.launches[1].map, undefined);
  assert.match(good.launches[1].loadgame, /forced\.zds$/);
  assert.equal(good.launches[1].cvars.sv_forcerandomclass, 1);
  const bad = engines(true);
  const out = await compareForcedClass({}, bad.deps);
  assert.equal(out.failed, 1);
  assert.match(out.lines[0], /^FAIL/);
  assert.deepEqual(bad.stopped, [1, 2]);
});
