// [Kaori-Chani] The run-once scenario: its lanes and their rounds, its scripts and configs, and the
// judge of each client's markers against the server's rounds.
import test from "node:test";
import assert from "node:assert/strict";
import { PCD, SCRIPT } from "../src/acs.mjs";
import { SPECIAL } from "../src/doomnums.mjs";
import { LANES, ONCE_TID, ROUNDS, LEAD_TICS, START, DONE, LOG, ROUND_TICS, LANE_X, ROUND,
  DECORATE, STRINGS, SCRIPTS, CONFIGS, buildOnceMap, buildOncePk3, lineCount, markCounts,
  serverFaults, clientFaults } from "../scenarios/netmirroronce.mjs";

test("the three dormant lanes stand west of the starts on one tid", () => {
  const things = buildOnceMap().things;
  const lanes = things.filter((t) => LANES.some((l) => l.ed === t.type));
  assert.deepEqual(lanes.map((c) => [c.x, c.y, c.id, c.dormant]),
    LANES.map((l) => [LANE_X, l.y, ONCE_TID, true]));
  const starts = things.filter((t) => t.type >= 1 && t.type <= 4);
  assert.equal(starts.length, 4);
  for (const s of starts) assert.ok(s.x > LANE_X);
  assert.ok(buildOncePk3().toString("latin1").includes("decorate.txt"));
});

test("each lane's rounds set the server's tics a mirror never runs, around one spawner", () => {
  for (const lane of LANES) {
    const body = DECORATE.slice(DECORATE.indexOf(`Actor ${lane.actor}`),
      DECORATE.indexOf(`Actor ${lane.mark}`));
    assert.ok(body.includes(`Actor ${lane.actor} ${lane.ed}`), lane.name);
    assert.ok(body.includes(`See:\n    TROO A ${LEAD_TICS}\n`
      + `    TROO A 0 ACS_NamedExecute("${START}", 0)\n  R0:`), lane.name);
    for (let i = 0; i < ROUNDS; ++i)
      assert.ok(body.includes(`  R${i}:\n${ROUND[lane.name](lane.mark)}`), `${lane.name} R${i}`);
    assert.ok(body.includes(`  Done:\n    TROO A 0 ACS_NamedExecute("${DONE}", 0)\n`
      + "    TROO A -1\n"), lane.name);
    assert.equal(body.split(`A_SpawnItemEx("${lane.mark}"`).length - 1, ROUNDS, lane.name);
    const mark = DECORATE.slice(DECORATE.indexOf(`Actor ${lane.mark}`));
    for (const line of ["+CLIENTSIDEONLY", "+NOINTERACTION", "TNT1 A 3000"])
      assert.ok(mark.includes(line), `${lane.name} ${line}`);
  }
  assert.match(ROUND.on("M"), /TROO A 10 A_SetTics\(2\)\n {4}TROO B 4 A_SpawnItemEx\("M"/);
  assert.match(ROUND.past("M"), /TROO B 0 A_SpawnItemEx\("M".*\n {4}TROO C 4\n {4}TROO D 8\n$/);
  assert.match(ROUND.twice("M"), /TROO A 1 A_SetTics\(10\)\n {4}TROO B 4 A_SpawnItemEx\("M"/);
  assert.equal(ROUND_TICS, 10 + 4 + 4);
});

test("script 1 wakes the lanes, and the named scripts log on the server alone", () => {
  assert.deepEqual(SCRIPTS.map((s) => [s.number ?? s.name, s.type]),
    [[1, SCRIPT.CLOSED], [START, SCRIPT.CLOSED], [DONE, SCRIPT.CLOSED]]);
  assert.deepEqual(SCRIPTS[0].code, [PCD.PUSHNUMBER, ONCE_TID, PCD.LSPEC1,
    SPECIAL.Thing_Activate, PCD.TERMINATE]);
  assert.deepEqual(STRINGS, [LOG[START], LOG[DONE]]);
  assert.deepEqual(SCRIPTS[2].code, [PCD.BEGINPRINT, PCD.PUSHNUMBER, 1, PCD.PRINTSTRING,
    PCD.ENDLOG, PCD.TERMINATE]);
});

test("markers are counted by lane", () => {
  const rows = [{ c: "ZxOnceMarkOn" }, { c: "ZxOnceMarkTwice" }, { c: "ZxOnceMarkTwice" },
    { c: "DoomImp" }];
  assert.deepEqual(markCounts(rows), { on: 1, past: 0, twice: 2 });
  assert.deepEqual(markCounts(undefined), { on: 0, past: 0, twice: 0 });
  assert.equal(lineCount("zxonce done\nzxonce done\n", LOG[DONE]), 2);
});

test("the server runs each lane once through and makes no marker", () => {
  const ran = `${LOG[START]}\n`.repeat(3) + `${LOG[DONE]}\n`.repeat(3);
  assert.deepEqual(serverFaults(ran, { on: 0, past: 0, twice: 0 }), []);
  assert.match(serverFaults(LOG[START], { on: 0, past: 0, twice: 0 })[0],
    /1 starts and 0 ends of the rounds, not 3 each/);
  assert.match(serverFaults(ran, { on: 2, past: 0, twice: 1 })[0],
    /it made 2 ZxOnceMarkOn, 1 ZxOnceMarkTwice, which only a client makes/);
});

test("a client fails each lane without one marker a round", () => {
  assert.deepEqual(clientFaults({ on: ROUNDS, past: ROUNDS, twice: ROUNDS }), []);
  assert.deepEqual(clientFaults({ on: 0, past: ROUNDS, twice: 2 * ROUNDS }), [
    `it made 0 ZxOnceMarkOn for the on lane's ${ROUNDS} rounds`,
    `it made ${2 * ROUNDS} ZxOnceMarkTwice for the twice lane's ${ROUNDS} rounds`]);
});

test("legacy is the control and level 3 the judged config", () => {
  assert.deepEqual(CONFIGS.map((c) => [c.name, c.players, c.observers]),
    [["legacy", 1, 1], ["snap3", 1, 1]]);
  assert.equal(CONFIGS[1].serverCvars.fua_snap_nolegacy, 3);
});
