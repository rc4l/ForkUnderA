// [Kaori-Chani] The weapon raise scenario: its guns, its script, its configs and its judges.
import test from "node:test";
import assert from "node:assert/strict";
import { readPk3, readWad } from "../src/udmf.mjs";
import { atLevel3 } from "../src/netplay.mjs";
import { SLOW, JUMP, QUICK, KEY, GUNS, RAISE_STEPS, SLOW_TICS, RAISE_TICS, LANES, DECORATE, SCRIPTS,
  CONFIGS, countIn, watchers, raiseFaults, laneFaults, buildWeaponRaisePk3 }
  from "../scenarios/netweaponraise.mjs";

const JOINER = "the late joiner", OTHER = "the player's client";

test("each watcher runs a gun's Ready entry once as it is raised", () => {
  assert.deepEqual(raiseFaults(0, 1, [[OTHER, 1], [JOINER, 1]]), []);
  assert.deepEqual(raiseFaults(0, 1, [[OTHER, 1], [JOINER, 0]]),
    [`the late joiner ran ${SLOW}'s Ready entry 0 times as it was raised, not once`]);
  assert.deepEqual(raiseFaults(2, 1, [[OTHER, 2], [JOINER, 1]]),
    [`the player's client ran ${QUICK}'s Ready entry 2 times as it was raised, not once`]);
  assert.deepEqual(raiseFaults(0, 0, [[JOINER, 0]]),
    [`the server ran ${SLOW}'s Ready entry 0 times, so the fixture is invalid`]);
  assert.match(raiseFaults(0, 1, [[JOINER, null]]).join(), /null times/);
});

test("a gun's own holder isn't a watcher, the other holder and the joiner are", () => {
  assert.deepEqual(watchers(["one", "two", "joiner"], 0), ["two", "joiner"]);
  assert.deepEqual(watchers(["one", "two", "joiner"], 1), ["one", "joiner"]);
});

test("a lane's returns to Ready run its entry on each watcher as often as on the server", () => {
  const [shot, refire] = LANES;
  assert.deepEqual(laneFaults(shot, 0, [1, 4], [[JOINER, 1, 4]]), []);
  assert.deepEqual(laneFaults(shot, 0, [1, 4], [[JOINER, 0, 3]]), [], "the raise's fault, once");
  assert.deepEqual(laneFaults(shot, 0, [1, 4], [[OTHER, 1, 4], [JOINER, 1, 5]]),
    [`the late joiner ran ${SLOW}'s Ready entry 4 times for 3 shot returns`]);
  assert.deepEqual(laneFaults(refire, 2, [4, 6], [[JOINER, 4, 6]]),
    [`the server's ${QUICK} came back to Ready 2 times in 1 refire presses, `
      + "so the fixture is invalid"]);
});

test("a machine's count is read from its log", () => {
  assert.equal(countIn("other 3\nzxreadied 12\n"), 12);
  assert.equal(countIn(""), null);
});

test("Ready's entry alone counts, and the slow raise outlasts a join's first records", () => {
  for (const g of GUNS) assert.ok(DECORATE.includes(`actor ${g} : Weapon`));
  assert.equal(DECORATE.split(`fua_SetActorData(${KEY}, `).length, GUNS.length + 1);
  assert.equal(DECORATE.split(`TNT1 A ${SLOW_TICS} A_Raise\n`).length, 3, "both slow guns");
  assert.equal(DECORATE.split(`A_JumpIfInventory("${JUMP}", 1, "Up")`).length, 2);
  assert.ok(DECORATE.includes(`TNT1 ${"A".repeat(RAISE_STEPS - 1)} 0 A_Raise\n`));
  assert.ok(RAISE_TICS > 10 * 35, `${RAISE_TICS} tics`);
  assert.deepEqual(LANES.map((l) => l.name), ["shot", "refire", "jump"]);
});

test("the pk3 holds the map, its script and the guns", () => {
  const files = readPk3(buildWeaponRaisePk3());
  assert.deepEqual(files.map((f) => f.name), ["maps/MAP01.wad", "decorate.txt"]);
  assert.deepEqual(readWad(files[0].data).map((l) => l.name),
    ["MAP01", "TEXTMAP", "BEHAVIOR", "ENDMAP"]);
  assert.ok(SCRIPTS[0].code.every(Number.isInteger));
});

test("legacy is the control, level 3 judged on a LAN and at 100 ms", () => {
  assert.deepEqual(CONFIGS.map((c) => [c.name, atLevel3(c), c.players, c.joinLag ?? 0]),
    [["legacy", false, 3, 0], ["snap3", true, 3, 0], ["snap3ping100", true, 3, 100]]);
  const matrixed = { ...CONFIGS[1], serverCvars: { ...CONFIGS[1].serverCvars,
    fua_snap_nolegacy: "3" } };
  assert.ok(atLevel3(matrixed), "the level a string under --matrix");
});
