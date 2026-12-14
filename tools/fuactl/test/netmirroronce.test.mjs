// [Kaori-Chani] The run-once scenario: its lanes and their rounds, its scripts and configs, and the
// judge of each client's markers, round by round, against the server's rounds.
import test from "node:test";
import assert from "node:assert/strict";
import { PCD, SCRIPT } from "../src/acs.mjs";
import { SPECIAL } from "../src/doomnums.mjs";
import { LANES, ONCE_TID, ROUNDS, LEAD_TICS, startScript, doneScript, startLog, doneLog,
  ROUND_TICS, LANE_X, STEP, ROUND, DECORATE, STRINGS, SCRIPTS, CONFIGS, buildOnceMap,
  buildOncePk3, lineCount, roundOf, markRounds, markCounts, offRounds, serverFaults,
  clientFaults, laneIds } from "../scenarios/netmirroronce.mjs";

test("the three dormant lanes stand west of the starts on one tid", () => {
  const things = buildOnceMap().things;
  const lanes = things.filter((t) => LANES.some((l) => l.ed === t.type));
  assert.deepEqual(lanes.map((c) => [c.x, c.y, c.id, c.dormant]),
    LANES.map((l) => [LANE_X, l.y, ONCE_TID, true]));
  const starts = things.filter((t) => t.type >= 1 && t.type <= 4);
  assert.equal(starts.length, 4);
  for (const s of starts) assert.ok(s.x > LANE_X + STEP * ROUNDS);
  assert.ok(buildOncePk3().toString("latin1").includes("decorate.txt"));
});

test("each lane's rounds set the server's tics a mirror never runs, around one spawner", () => {
  for (const lane of LANES) {
    const body = DECORATE.slice(DECORATE.indexOf(`Actor ${lane.actor}`),
      DECORATE.indexOf(`Actor ${lane.mark}`));
    assert.ok(body.includes(`Actor ${lane.actor} ${lane.ed}`), lane.name);
    assert.ok(body.includes(`See:\n    TROO A ${LEAD_TICS}\n`
      + `    TROO A 0 ACS_NamedExecute("${startScript(lane)}", 0)\n  R0:`), lane.name);
    for (let i = 0; i < ROUNDS; ++i)
      assert.ok(body.includes(`  R${i}:\n${ROUND[lane.name](lane.mark, i)}`), `${lane.name} R${i}`);
    assert.ok(body.includes(`  Done:\n    TROO A 0 ACS_NamedExecute("${doneScript(lane)}", 0)\n`
      + "    TROO A -1\n"), lane.name);
    assert.equal(body.split(`A_SpawnItemEx("${lane.mark}"`).length - 1, ROUNDS, lane.name);
    const mark = DECORATE.slice(DECORATE.indexOf(`Actor ${lane.mark}`));
    for (const line of ["+CLIENTSIDEONLY", "+NOINTERACTION", "TNT1 A 3000"])
      assert.ok(mark.includes(line), `${lane.name} ${line}`);
  }
  assert.match(ROUND.on("M", 0), /TROO A 10 A_SetTics\(2\)\n {4}TROO B 4 A_SpawnItemEx\("M"/);
  assert.match(ROUND.past("M", 0),
    /TROO B 0 A_SpawnItemEx\("M".*\n {4}TROO C 4\n {4}TROO D 8\n$/);
  assert.match(ROUND.twice("M", 0), /TROO A 1 A_SetTics\(10\)\n {4}TROO B 4 A_SpawnItemEx\("M"/);
  assert.equal(ROUND_TICS, 10 + 4 + 4);
});

test("each round's marker spawns a step further ahead", () => {
  assert.ok(ROUND.on("M", 0).includes('A_SpawnItemEx("M", 0, 0, 0, 0, 0, 0, 0, '));
  assert.ok(ROUND.past("M", 3).includes(`A_SpawnItemEx("M", ${3 * STEP}, 0, 0, 0, 0, 0, 0, `));
  assert.ok(ROUND.twice("M", 19).includes(`A_SpawnItemEx("M", ${19 * STEP}, 0, 0, `));
  assert.ok(LANES.every((l, k) => k === 0 || l.y - LANES[k - 1].y > STEP * ROUNDS / 2));
});

test("each lane starts and ends its own scripts, which log on the server alone", () => {
  assert.deepEqual(SCRIPTS.map((s) => [s.number ?? s.name, s.type]),
    [[1, SCRIPT.CLOSED], ["ZxOnceStart_on", SCRIPT.CLOSED], ["ZxOnceDone_on", SCRIPT.CLOSED],
      ["ZxOnceStart_past", SCRIPT.CLOSED], ["ZxOnceDone_past", SCRIPT.CLOSED],
      ["ZxOnceStart_twice", SCRIPT.CLOSED], ["ZxOnceDone_twice", SCRIPT.CLOSED]]);
  assert.deepEqual(SCRIPTS[0].code, [PCD.PUSHNUMBER, ONCE_TID, PCD.LSPEC1,
    SPECIAL.Thing_Activate, PCD.TERMINATE]);
  assert.deepEqual(STRINGS, ["zxonce on start", "zxonce on done", "zxonce past start",
    "zxonce past done", "zxonce twice start", "zxonce twice done"]);
  SCRIPTS.slice(1).forEach((s, k) => assert.deepEqual(s.code, [PCD.BEGINPRINT, PCD.PUSHNUMBER, k,
    PCD.PRINTSTRING, PCD.ENDLOG, PCD.TERMINATE]));
});

const at = (lane, i, d = 0) => ({ c: lane.mark, x: LANE_X + STEP * i + d, y: lane.y });

test("a marker's round comes from its distance to its lane's monster", () => {
  const [on, past] = LANES;
  assert.equal(roundOf(at(on, 0), on), 0);
  assert.equal(roundOf(at(past, 7), past), 7);
  assert.equal(roundOf(at(past, 7, 1), past), 7);
  assert.equal(roundOf({ x: LANE_X, y: past.y - STEP * 5 }, past), 5, "any direction");
  assert.equal(roundOf(at(on, 3, STEP / 2), on), -1, "between rounds");
  assert.equal(roundOf(at(on, ROUNDS), on), -1, "past the last");
});

test("markers are counted by lane and round", () => {
  const [on, , twice] = LANES;
  const rows = [at(on, 0), at(twice, 4), at(twice, 4), at(twice, 5, STEP / 2), { c: "DoomImp" }];
  const by = markRounds(rows);
  assert.equal(by.on.rounds[0], 1);
  assert.equal(by.twice.rounds[4], 2);
  assert.equal(by.twice.stray, 1);
  assert.deepEqual(markCounts(rows), { on: 1, past: 0, twice: 3 });
  assert.deepEqual(markCounts(undefined), { on: 0, past: 0, twice: 0 });
  assert.equal(lineCount("zxonce on done\nzxonce on done\n", doneLog(on)), 2);
});

const full = (lane, skip = [], twice = []) => Array.from({ length: ROUNDS }, (_, i) => i)
  .filter((i) => !skip.includes(i)).flatMap((i) => (twice.includes(i)
    ? [at(lane, i), at(lane, i)] : [at(lane, i)]));

test("a lane's rounds off one are named", () => {
  const [on] = LANES;
  assert.deepEqual(offRounds(markRounds(full(on)).on), []);
  assert.deepEqual(offRounds(markRounds([...full(on, [0], [7]), at(on, 2, 3)]).on),
    ["r0 x0", "r7 x2", "1 in no round"]);
});

test("the server runs each lane once through and makes no marker", () => {
  const ran = LANES.map((l) => `${startLog(l)}\n${doneLog(l)}\n`).join("");
  const none = { on: 0, past: 0, twice: 0 };
  assert.deepEqual(serverFaults(ran, none), []);
  assert.deepEqual(serverFaults(ran.replace(doneLog(LANES[1]), ""), none),
    ["its past lane logged 1 starts and 0 ends of the rounds, not one each"]);
  assert.equal(serverFaults(`${startLog(LANES[0])}\n`, none).length, 3);
  assert.match(serverFaults(ran, { on: 2, past: 0, twice: 1 })[0],
    /it made 2 ZxOnceMarkOn, 1 ZxOnceMarkTwice, which only a client makes/);
});

test("a client fails each lane without one marker a round, naming the rounds", () => {
  const [on, past, twice] = LANES;
  assert.deepEqual(clientFaults(markRounds([...full(on), ...full(past), ...full(twice)])), []);
  assert.deepEqual(clientFaults(markRounds([...full(on), ...full(past, [0]),
    ...full(twice, [], [3, 11])])), [
    `it made 19 ZxOnceMarkPast for the past lane's ${ROUNDS} rounds (r0 x0)`,
    `it made 22 ZxOnceMarkTwice for the twice lane's ${ROUNDS} rounds (r3 x2, r11 x2)`]);
  assert.deepEqual(clientFaults(markRounds([...full(past), ...full(twice)])),
    [`it made 0 ZxOnceMarkOn for the on lane's ${ROUNDS} rounds (${Array.from({ length: ROUNDS },
      (_, i) => `r${i} x0`).join(", ")})`]);
});

test("legacy is the control and level 3 the judged config", () => {
  assert.deepEqual(CONFIGS.map((c) => [c.name, c.players, c.observers]),
    [["legacy", 1, 1], ["snap3", 1, 1]]);
  assert.equal(CONFIGS[1].serverCvars.fua_snap_nolegacy, 3);
});

test("each lane's monster is found by class with its server net id", () => {
  const rows = [{ c: "ZxOncePast", netid: 41 }, { c: "ZxOnceTwice", netid: 0 },
    { c: "ZxOnceTwice", netid: 42 }, { c: "ZxOnceMarkOn", netid: 7 }];
  assert.deepEqual(laneIds(rows), { on: 0, past: 41, twice: 42 });
  assert.deepEqual(laneIds(undefined), { on: 0, past: 0, twice: 0 });
});
