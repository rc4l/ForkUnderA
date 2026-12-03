// [Doruk-Aksoy] The boss-flags scenario: its maps, MAPINFO and monster, and its judges of the tagged floor.
import test from "node:test";
import assert from "node:assert/strict";
import { DECORATE, MAPINFO, MAPS, RAISED, buildBossMap, buildBossPk3, judgeFloor, judgeLaunch, judgeNetplay } from "../scenarios/mbfbossdeath.mjs";

test("each map has only e1m8special, a raised tag 666 floor and its boss", () => {
  assert.doesNotMatch(MAPINFO, /baronspecial/);
  assert.equal(MAPINFO.match(/e1m8special/g).length, Object.keys(MAPS).length);
  assert.ok(DECORATE.includes("+E1M8BOSS") && DECORATE.includes("A_BossDeath"));
  for (const name of Object.keys(MAPS)) {
    const m = buildBossMap(name);
    assert.ok(m.sectors.some((s) => s.id === 666 && s.heightfloor === RAISED), name);
    assert.ok(m.things.some((t) => t.type === MAPS[name].boss), name);
  }
  assert.ok(buildBossPk3().toString("latin1").includes("mapinfo.txt"));
});

test("judgeFloor wants the floor lowered", () => {
  assert.deepEqual(judgeFloor(0, "x", "it"), []);
  assert.deepEqual(judgeFloor(RAISED, "x", "it"), [`x: the tag 666 floor stayed at ${RAISED} after it died`]);
  assert.deepEqual(judgeFloor(null, "x", "it"), ["x: the tagged floor could not be read"]);
});

const deps = (floor) => ({ waitTics: async () => {}, exec: async () => "", floor: async () => floor });

test("judgeLaunch kills the boss and reads the floor", async () => {
  assert.equal((await judgeLaunch("c", null, "MAP01 vk", {}, deps(0))).failed, 0);
  assert.match((await judgeLaunch("c", null, "MAP02 vk", {}, deps(RAISED))).line, /the stock Baron died/);
});

test("judgeNetplay reads the server's and every client's floor", async () => {
  const set = { server: { c: "s", role: "server" }, clients: [{ c: "p", role: "player", player: 0 }] };
  assert.equal((await judgeNetplay(set, "MAP01 lan", deps(0))).failed, 0);
  assert.equal((await judgeNetplay(set, "lan", { ...deps(RAISED), map: "MAP02" })).failed, 1);
});
