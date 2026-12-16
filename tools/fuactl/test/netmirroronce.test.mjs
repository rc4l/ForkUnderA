// [Kaori-Chani] The run-once scenario: its lanes and their rounds, its scripts and configs, and the
// judge of each client's markers, round by round, against the server's rounds.
import test from "node:test";
import assert from "node:assert/strict";
import { PCD, SCRIPT } from "../src/acs.mjs";
import { SPECIAL } from "../src/doomnums.mjs";
import { LANES, ONCE_TID, ROUNDS, LEAD_TICS, startScript, doneScript, startLog, doneLog,
  ROUND_TICS, LANE_X, STEP, ROUND, DECORATE, STRINGS, SCRIPTS, CONFIGS, buildOnceMap,
  buildOncePk3, lineCount, roundOf, markRounds, markCounts, offRounds, serverFaults,
  clientFaults, laneIds, LOOP, LOOPS, LOOP_TICS, LOOP_DONE, LOOP_DELAY, LOOP_START, loopCount,
  loopServerFaults, loopClientFaults, HOLDBACK, HOLDBACK_GAP, LOOP_STATE, loopRounds,
  loopRoundFaults, b45Text }
  from "../scenarios/netmirroronce.mjs";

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
      ["ZxOnceStart_twice", SCRIPT.CLOSED], ["ZxOnceDone_twice", SCRIPT.CLOSED],
      ["ZxOnceStart_loop", SCRIPT.CLOSED], ["ZxOnceDone_loop", SCRIPT.CLOSED]]);
  assert.deepEqual(SCRIPTS[0].code, [PCD.PUSHNUMBER, ONCE_TID, PCD.LSPEC1,
    SPECIAL.Thing_Activate, PCD.TERMINATE]);
  assert.deepEqual(STRINGS, ["zxonce on start", "zxonce on done", "zxonce past start",
    "zxonce past done", "zxonce twice start", "zxonce twice done", "zxonce loop start",
    "zxonce loop done", "LoopDone"]);
  SCRIPTS.slice(1, 7).forEach((s, k) => assert.deepEqual(s.code, [PCD.BEGINPRINT,
    PCD.PUSHNUMBER, k,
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

test("legacy is the control and level 3 the judged config, then the loop under holdback", () => {
  assert.deepEqual(CONFIGS.map((c) => [c.name, c.players, c.observers, !!c.loopOnly]),
    [["legacy", 1, 1, false], ["snap3", 1, 1, false], ["snap3hold", 1, 1, true]]);
  assert.equal(CONFIGS[1].serverCvars.fua_snap_nolegacy, 3);
  assert.equal(CONFIGS[2].serverCvars.fua_snap_nolegacy, 3);
  assert.deepEqual([CONFIGS[2].holdback, CONFIGS[2].holdbackGap], [HOLDBACK, HOLDBACK_GAP]);
  assert.deepEqual(CONFIGS.map((c) => !!c.byRuns), [false, false, true]);
  assert.ok(HOLDBACK > 0 && HOLDBACK < 100, "some datagrams on time, so the mirror's phase moves");
});

test("each lane's monster is found by class with its server net id", () => {
  const rows = [{ c: "ZxOncePast", netid: 41 }, { c: "ZxOnceTwice", netid: 0 },
    { c: "ZxOnceTwice", netid: 42 }, { c: "ZxOnceMarkOn", netid: 7 }];
  assert.deepEqual(laneIds([...rows, { c: "ZxOnceLoop", netid: 43 }]),
    { on: 0, past: 41, twice: 42, loop: 43 });
  assert.deepEqual(laneIds(undefined), { on: 0, past: 0, twice: 0, loop: 0 });
});

test("the loop lane's one state loops onto itself, a marker each time round", () => {
  const body = DECORATE.slice(DECORATE.indexOf(`Actor ${LOOP.actor}`),
    DECORATE.indexOf(`Actor ${LOOP.mark}`));
  assert.ok(body.includes(`Actor ${LOOP.actor} ${LOOP.ed}`));
  assert.ok(body.includes(`See:\n    TROO A ${LEAD_TICS}\n`
    + `    TROO A 0 ACS_NamedExecute("${startScript(LOOP)}", 0)\n  Looping:\n`
    + `    TROO E ${LOOP_TICS} A_SpawnItemEx("${LOOP.mark}", 0, 0, 0, `));
  assert.match(body, /SXF_CLIENTSIDE\)\n {4}Loop\n {2}LoopDone:\n/);
  assert.ok(body.includes(`  ${LOOP_DONE}:\n    TROO A 0 `
    + `ACS_NamedExecute("${doneScript(LOOP)}", 0)\n    TROO A -1\n`));
  assert.equal(body.split("A_SpawnItemEx(").length - 1, 1);
  const mark = DECORATE.slice(DECORATE.indexOf(`Actor ${LOOP.mark}`));
  for (const line of ["+CLIENTSIDEONLY", "+NOINTERACTION", "TNT1 A 3000"])
    assert.ok(mark.includes(line), line);
  const loop = buildOnceMap().things.filter((t) => t.type === LOOP.ed);
  assert.deepEqual(loop.map((c) => [c.x, c.y, c.id, c.dormant]),
    [[LANE_X, LOOP.y, ONCE_TID, true]]);
  assert.ok(LOOP.y - LANES[LANES.length - 1].y > STEP * ROUNDS / 2);
});

test("the loop's script ends it inside its last time round, from either first tic", () => {
  for (const first of [0, 1]) {
    const at = first + LOOP_DELAY;
    assert.ok(at > LOOP_TICS * (LOOPS - 1) && at < LOOP_TICS * LOOPS, `from ${first}`);
  }
  const done = STRINGS.indexOf(LOOP_DONE);
  assert.deepEqual(LOOP_START, [PCD.BEGINPRINT, PCD.PUSHNUMBER, 6, PCD.PRINTSTRING, PCD.ENDLOG,
    PCD.DELAYDIRECT, LOOP_DELAY, PCD.PUSHNUMBER, 0, PCD.PUSHNUMBER, done, PCD.TAGSTRING,
    PCD.PUSHNUMBER, 0, PCD.SETACTORSTATE, PCD.DROP, PCD.TERMINATE]);
  assert.deepEqual(SCRIPTS[7].code, LOOP_START);
  assert.deepEqual(SCRIPTS[8].code, [PCD.BEGINPRINT, PCD.PUSHNUMBER, 7, PCD.PRINTSTRING,
    PCD.ENDLOG, PCD.TERMINATE]);
});

test("the loop is judged by count, once through on the server and once a time round", () => {
  const rows = [...Array(LOOPS).fill({ c: LOOP.mark }), { c: "ZxOnceMarkOn" }];
  assert.equal(loopCount(rows), LOOPS);
  assert.equal(loopCount(undefined), 0);
  assert.deepEqual(loopClientFaults(LOOPS), []);
  assert.deepEqual(loopClientFaults(LOOPS + 2),
    [`it made ${LOOPS + 2} ZxOnceMarkLoop for the loop lane's ${LOOPS} times round`]);
  const ran = `${startLog(LOOP)}\n${doneLog(LOOP)}\n`;
  assert.deepEqual(loopServerFaults(ran, 0), []);
  assert.deepEqual(loopServerFaults(startLog(LOOP), 3), [
    "its loop lane logged 1 starts and 0 ends, not one each",
    "it made 3 ZxOnceMarkLoop, which only a client makes"]);
});

// [Kaori-Chani] A loop mirror's draw lines: a step that ran its state, or a record's verdict.
const runLine = (id, clock, state = LOOP_STATE, runs = 1) =>
  `[jumpdraw] mirror id ${id} gametic 700 once state ${state} clock ${clock} runs ${runs}`;
const verdictLine = (id, verdict, state, age, newest) =>
  `[jumpdraw] mirror id ${id} gametic 700 verdict ${verdict} state ${state} age ${age} `
  + `newest ${newest}`;
const laps = (from, n) => Array.from({ length: n }, (_, i) => from + LOOP_TICS * i);

test("Looping is the loop monster's fourth state, after Spawn, See and See's call", () => {
  const body = DECORATE.slice(DECORATE.indexOf(`Actor ${LOOP.actor}`),
    DECORATE.indexOf(`Actor ${LOOP.mark}`));
  const states = body.slice(body.indexOf("Spawn:"), body.indexOf("  Looping:")).split("\n")
    .filter((l) => /^\s+TROO /.test(l));
  assert.equal(states.length, LOOP_STATE);
});

test("4bc44d9's observer ran two rounds twice, which no lap-late exit excuses (c44d11)", () => {
  const text = [verdictLine(68, "walked", LOOP_STATE, 0, 940), ...laps(939, 2).map((c) =>
    runLine(68, c)), verdictLine(68, "behind", LOOP_STATE, 4, 944), runLine(68, 939, LOOP_STATE, 0),
  ...laps(939, LOOPS).map((c) => runLine(68, c)), runLine(67, 939), runLine(68, 940, 0),
  verdictLine(68, "jump", 5, 0, 1097)].join("\n");
  const r = loopRounds(text, 68);
  assert.deepEqual([r.runs, r.rounds.length, r.twice, r.excused],
    [LOOPS + 2, LOOPS, [939, 943], []]);
  assert.deepEqual(loopRoundFaults(r, LOOPS + 2),
    ["its loop mirror ran 2 rounds twice (939, 943)"]);
  assert.equal(b45Text(r), "B.45 excuses none");
});

test("4bc44d9's player ran two rounds past the end, which its 11-tic-late exit excuses", () => {
  const text = [...laps(939, LOOPS + 2).map((c) => runLine(68, c)),
    verdictLine(68, "jump", 5, 11, 1108)].join("\n");
  const r = loopRounds(text, 68);
  assert.deepEqual([r.runs, r.twice, r.excused], [LOOPS + 2, [], [1099, 1103]]);
  assert.deepEqual(loopRoundFaults(r, LOOPS + 2), []);
  assert.equal(b45Text(r), "B.45 excuses rounds 1099, 1103");
  const onTime = loopRounds(text.replace("age 11 newest 1108", "age 3 newest 1100"), 68);
  assert.deepEqual(loopRoundFaults(onTime, LOOPS + 2),
    [`its loop mirror ran ${LOOPS + 2} rounds, 0 excused as B.45, for the loop lane's ${LOOPS}`]);
  assert.deepEqual(loopRoundFaults(r, LOOPS), [`it made ${LOOPS} ZxOnceMarkLoop for its loop `
    + `mirror's ${LOOPS + 2} runs`]);
});
