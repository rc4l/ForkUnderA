// [Kaori-Chani] The time freezer scenario: its map, classes and scripts, and the judges of each
// machine's runs, balls and marks.
import test from "node:test";
import assert from "node:assert/strict";
import { readFileSync } from "node:fs";
import { PCD, SCRIPTF } from "../src/acs.mjs";
import { FREEZER, CLOCK, MARK, BALL, CANARY, LOCAL_CANARY, CLOCK_ED, GUNNER_ED, CANARY_ED,
  LOCAL_CANARY_ED, GUNNER_TID, CANARY_TID, LOCAL_CANARY_TID, FREEZE_TICS, BLINK_TICS, PERIOD,
  HELD_TICS, BALL_SPEED, FLIGHT_TICS, HANG_TICS, STEADY_TICS, RUN_SLACK, SUM_SLACK,
  BLINK_SLACK, THAW_TICS, PHASE_SLACK, HANG_SLACK, ROOM, DECORATE, SCRIPTS, STRINGS, CONFIGS,
  watchScript, buildFreezeMap, buildFreezePk3, runsOf, phasesOf, frozenTics, phaseGap,
  serverFaults, freezesOf, runFaults, hangFaults, hangFigure, walkFaults }
  from "../scenarios/netfreeze.mjs";

const section = (name) => {
  const from = DECORATE.indexOf(`Actor ${name}`);
  const next = DECORATE.indexOf("\nActor ", from + 1);
  return DECORATE.slice(from, next < 0 ? undefined : next);
};
const engine = (rel) => readFileSync(new URL(`../../../src/zandronum/src/${rel}`, import.meta.url),
  "latin1");

test("the map stands a gunner, a clock and both canaries, with a start for each seat", () => {
  const things = buildFreezeMap().things;
  const one = (type) => things.filter((t) => t.type === type);
  assert.deepEqual([[GUNNER_ED, GUNNER_TID], [CANARY_ED, CANARY_TID],
    [LOCAL_CANARY_ED, LOCAL_CANARY_TID]].map(([ed, tid]) => one(ed).map((t) => t.id === tid)),
  [[true], [true], [true]]);
  assert.equal(one(CLOCK_ED).length, 1);
  assert.equal(things.filter((t) => t.type >= 1 && t.type <= 4).length, 4);
  assert.ok(buildFreezePk3().toString("latin1").includes("decorate.txt"));
});

test("the freezer's blink is the engine's", () => {
  const src = engine("g_shared/a_artifacts.cpp");
  assert.match(src, /EffectTics > 4\*32/);
  assert.equal(BLINK_TICS, 4 * 32);
  assert.ok(section(FREEZER).includes(`: PowerTimeFreezer`));
  assert.ok(section(FREEZER).includes(`Powerup.Duration ${FREEZE_TICS}`));
  assert.ok(HANG_TICS + 35 < FREEZE_TICS - BLINK_TICS, "the balls are read while it holds solid");
});

test("a freeze stops the canaries, and only a client holds the local one", () => {
  for (const name of [CANARY, LOCAL_CANARY]) {
    const c = section(name);
    assert.ok(c.includes("-NOTIMEFREEZE"), name);
    assert.ok(c.includes('TNT1 A 1 A_SetUserVar("user_ran", user_ran + 1)'), name);
    assert.equal(c.includes("+CLIENTSIDEONLY"), name === LOCAL_CANARY);
  }
});

test("the clock's walk is one period, its last state spawning a client-side mark", () => {
  const c = section(CLOCK);
  assert.ok(c.includes(`TROO A ${PERIOD - 1}\n`));
  assert.match(c, new RegExp(`TROO B 1 A_SpawnItemEx\\("${MARK}"[^\\n]*SXF_CLIENTSIDE\\)`));
  assert.ok(section(MARK).includes("+CLIENTSIDEONLY"));
});

test("no ball reaches the wall before the last read", () => {
  assert.ok(section(BALL).includes(`Speed ${BALL_SPEED}`));
  const flight = 2 * (FLIGHT_TICS + FREEZE_TICS + 70);
  assert.ok(64 + flight * BALL_SPEED < ROOM[0]);
});

test("the client's watch is CLIENTSIDE, the give NET, and both watches are one script", () => {
  const by = Object.fromEntries(SCRIPTS.map((s) => [s.number, s]));
  assert.equal(by[2].flags, SCRIPTF.NET);
  assert.equal(by[3].flags, undefined);
  assert.equal(by[4].flags, SCRIPTF.CLIENTSIDE);
  const a = watchScript(CANARY_TID)(0), b = watchScript(LOCAL_CANARY_TID)(0);
  assert.equal(a.length, b.length);
  const differ = a.map((w, k) => [w, b[k]]).filter(([x, y]) => x !== y);
  assert.deepEqual(differ, [[CANARY_TID, LOCAL_CANARY_TID]]);
  assert.ok(by[2].code(0).includes(PCD.GIVEINVENTORY));
  assert.ok(STRINGS.includes(FREEZER));
});

test("the runs leave out the watch's first, and frozen ones are every other from there", () => {
  const text = "zxrun 57\nzxphase 3\nzxrun 152\nzxrun 2\nzxrun 14\nzxphase 19\n";
  assert.deepEqual(runsOf(text), [152, 2, 14]);
  assert.deepEqual(phasesOf(text), [3, 19]);
  assert.equal(frozenTics(runsOf(text)), 166);
  assert.deepEqual(runsOf(""), []);
});

const blink = [...Array(27).keys()].map((k) => (k === 0 ? 170 : 2));
const good = [...blink, 40, ...blink];

test("the server must have frozen, blinked and had a ball in flight", () => {
  assert.deepEqual(serverFaults(good, [[1], [1, 2]]), []);
  assert.match(serverFaults([5, 2, 5], [[1], [1]])[0], /froze for 10 tics, under the 304/);
  assert.match(serverFaults([400, 9, 5], [[1], [1]])[0], /3 times, so no blink/);
  assert.match(serverFaults(good, [[1], []])[0], /no ball in flight/);
});

test("a client's runs are the server's within the slack", () => {
  assert.deepEqual(freezesOf(good), { freezes: [blink, blink], thaws: [40] });
  assert.ok(THAW_TICS > 2 + 4 * BLINK_SLACK, "no merged blink's thaw is a freeze's end");
  assert.deepEqual(runFaults(good, good), []);
  const at = (k, d) => good.map((r, i) => (i === k ? r + d : r));
  assert.deepEqual(runFaults(at(27, RUN_SLACK), good), []);
  assert.match(runFaults([], good)[0], /froze 1 times, thawed over 32 tics between, .* server's 2/);
  assert.match(runFaults(at(27, RUN_SLACK + 1), good)[0],
    /thawed for 43 tics after freeze 1, .* 40/);
  assert.match(runFaults(at(28, RUN_SLACK + 1), good)[0],
    /freeze 2: 1 runs are over 2 tics off the server's, the first run 1, 173 tics to 170/);
  assert.match(runFaults(at(3, RUN_SLACK + 1), good)[0], /freeze 1: 1 runs .* run 4, 5 tics to 2/);
  const more = good.map((r, k) => (k < 2 * (SUM_SLACK + 1) && k % 2 === 0 ? r + 1 : r));
  assert.ok(runFaults(more, good).some((f) => /froze for 5 tics more than/.test(f)));
  assert.match(runFaults(good.map((r, k) => (k % 2 === 0 ? r - 1 : r)), good).at(-1), /fewer than/);
});

test("a late snapshot may merge or split a blink, and nothing else", () => {
  const merge = (runs, k) => [...runs.slice(0, k), runs[k] + runs[k + 1] + runs[k + 2],
    ...runs.slice(k + 3)];
  const split = (runs, k, a, b, c) => [...runs.slice(0, k), a, b, c, ...runs.slice(k + 1)];
  assert.deepEqual(runFaults(merge(good, 4), good), []);
  assert.deepEqual(runFaults(merge(merge(good, 4), 11), good), [], "two");
  assert.deepEqual(runFaults(merge(good, 32), good), [], "in the second freeze");
  assert.match(runFaults(merge(merge(merge(good, 4), 8), 13), good)[0], /blinked in 21 runs/);
  assert.match(runFaults(merge(good, 0), good)[0], /freeze 1: 1 runs .* the first run 1, 174 /,
    "the solid part has no room");
  // [Kaori-Chani] A tic skipped in the gap, early, midway and late, and after the last thaw.
  assert.ok(runFaults(split(good, 27, 9, 1, 30), good).length);
  assert.ok(runFaults(split([...blink, 92, ...blink], 27, 37, 1, 54),
    [...blink, 92, ...blink]).some((f) => /froze 3 times/.test(f)));
  assert.ok(runFaults(split(good, 27, 36, 1, 3), good).length);
  assert.ok(runFaults([...good, 60, 1], good).some((f) => /froze 3 times/.test(f)));
  assert.match(runFaults([...good, 9, 1], good)[0], /freeze 2 ended 232 tics on, not .* 222/);
});

test("a hanging ball stands where the server's does", () => {
  const server = [[144], [144, 600]];
  assert.deepEqual(hangFaults([[144 + HANG_SLACK], [143, 600]], server), []);
  assert.match(hangFaults([[284], [144, 600]], server)[0], /freeze 1: a ball hangs 140\.0 units/);
  assert.match(hangFaults([[144], [600]], server)[0], /freeze 2: it shows 1 balls, not .* 2/);
  assert.equal(hangFigure([[144], [134, 601]], server), 10);
  assert.equal(hangFigure([[144], [600]], server), null);
});

test("the walk comes out of the freezes at the phase it went in", () => {
  assert.equal(phaseGap(23, 1), 2);
  assert.equal(phaseGap(1, 23), 2);
  assert.equal(phaseGap(3, 15), PERIOD / 2);
  assert.deepEqual(walkFaults([23, 0, 23, 23], [1, 0, 1, 2]), []);
  assert.match(walkFaults([23, 0, 23], [4, 4, 5])[0], /5 tics off where it went in/);
  assert.match(walkFaults([1, 1], [1, 1, 1])[0], /left 2 marks before/);
  assert.ok(STEADY_TICS >= 5 * PERIOD);
  assert.ok(PHASE_SLACK < PERIOD / 4);
  assert.ok(phaseGap(HELD_TICS, 0) > 2 * PHASE_SLACK);
});

test("the seats are a freezer and two watchers, on the legacy commands and at level 3", () => {
  assert.deepEqual(CONFIGS.map((c) => [c.name, c.serverCvars.fua_snap,
    c.serverCvars.fua_snap_nolegacy, c.lag]), [["legacy", 0, 0, undefined],
    ["snap3", 1, 3, undefined], ["snap3ping100", 1, 3, "100,100"]]);
  for (const c of CONFIGS) assert.deepEqual([c.players, c.observers], [2, 1]);
  assert.deepEqual(CONFIGS.map((c) => !!c.control), [true, false, false]);
});
