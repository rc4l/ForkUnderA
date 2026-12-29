import test from "node:test";
import assert from "node:assert/strict";
import { CHAINS, LOOPS, JOINS, FIRSTS, ROUNDS, FRAMES, FIRST_COUNT, LANE_FIRST_STATE, LOOP_E_STATE, JOIN_E_STATE, LANE_X, STEP,
  DECORATE, SCRIPTS, entryOffset, frameTics, chainSpan, logged, perTic, ticDiffs, chainMarks, offMarks, runTics, clockOffset,
  chainClockFaults, serverFaults, lapFaults, joinFaults, laneIds, firstOf, laneTid, startLog, doneLog, lapLog, enterLog,
  refuseFaults, REFUSE_SCRIPT, buildSubticPk3 } from "../scenarios/netsubtic.mjs";

const [whole, frac, sped] = CHAINS;
const runsOf = (id, state, clocks) => clocks.map((clock) => ({ id, state, clock }));

test("a chain frame starts on the tic its time falls in, at its lane's speed", () => {
  assert.deepEqual([0, 1, 2, 3, 4, 5].map((k) => entryOffset(k, 0.75)), [0, 1, 2, 3, 3, 4]);
  assert.equal(frameTics(sped), 1.25);
  assert.equal(frameTics(frac), 0.75);
  assert.equal(chainSpan(whole), ROUNDS * FRAMES.length);
  assert.equal(chainSpan(frac), 30);
  assert.equal(chainSpan(sped), 50);
});

test("the lanes' actors and scripts are the shape the judge reads", () => {
  assert.match(DECORATE, /Actor ZxSubChainFrac 20502[\s\S]*?See:\n {4}TROO A 210\n[^\n]*\n {2}Melee:\n {4}TROO E 0\.75 /);
  assert.match(DECORATE, /Actor ZxSubLoopQuarter 20504[\s\S]*?Looping:\n {4}TROO E 0 [^\n]*qloop_lap[^\n]*\n {4}TROO E 0\.25 /);
  assert.match(DECORATE, /Actor ZxSubJoinFrac 20507[\s\S]*?Spawn:\n {4}TROO A -1\n {4}Stop\n {2}Looping:\n {4}TROO E 0 /);
  assert.match(DECORATE, /Actor ZxSubMark_jfrac_E[\s\S]*?TNT1 A 1\n/);
  assert.match(DECORATE, /Actor ZxSubFirstFrac\n[\s\S]*?TROO G 0\.5 [^\n]*\n {4}TROO H 1000 /);
  assert.deepEqual(SCRIPTS.filter((s) => s.number).map((s) => s.number), [1, 2, 3, REFUSE_SCRIPT, 4]);
  assert.equal(laneTid(sped), 32);
  assert.equal(laneTid(whole), 31);
  assert.ok(buildSubticPk3().length > 0);
});

test("logged reads each tic a prefix was logged with, and only that prefix", () => {
  const text = `zxsub whole start 40\nzxsub wloop lap 41\nzxsub whole start 50\nzxsub whole done 60\n`;
  assert.deepEqual(logged(text, startLog(whole)), [40, 50]);
  assert.deepEqual(logged(text, doneLog(whole)), [60]);
  assert.deepEqual(logged(undefined, lapLog(LOOPS[0])), []);
});

test("ticDiffs names the tics two counts differ on, the first few", () => {
  assert.deepEqual(ticDiffs(perTic([1, 2, 2]), perTic([1, 2, 2])), []);
  assert.deepEqual(ticDiffs(perTic([1, 2, 2]), perTic([1, 2, 3])), ["tic 2: 1 for 2", "tic 3: 1 for 0"]);
  assert.equal(ticDiffs(perTic([1, 2, 3, 4, 5, 6]), new Map()).length, 4);
});

test("chainMarks counts each round's frame by where it stands, and offMarks names the gaps and strays", () => {
  const at = (lane, f, i) => ({ c: `ZxSubMark_${lane.name}_${f}`, x: LANE_X + STEP * i, y: lane.y });
  const rows = [];
  for (let i = 0; i < ROUNDS; i += 1) for (const f of FRAMES) rows.push(at(frac, f, i));
  assert.deepEqual(offMarks(chainMarks(rows).frac), []);
  rows.push(at(frac, "E", 3), { c: "ZxSubMark_frac_F", x: LANE_X + 3, y: frac.y });
  rows.splice(0, 1);
  assert.deepEqual(offMarks(chainMarks(rows).frac), ["r0 E x0", "r3 E x2", "1 in no round"]);
});

test("chainClockFaults wants each frame once, on its start's tic past its offset", () => {
  const count = ROUNDS * FRAMES.length;
  const good = Array.from({ length: count }, (_, k) => ({ id: 5, state: LANE_FIRST_STATE + k, clock: 100 + entryOffset(k, 0.75) }));
  assert.deepEqual(chainClockFaults(good, 5, frac, 100), []);
  const bad = good.map((r, k) => (k === 2 ? { ...r, clock: r.clock + 1 } : r)).concat([{ ...good[4] }]);
  assert.deepEqual(chainClockFaults(bad, 5, frac, 100), ["its frac mirror: frame 2 at tic 103, not 102, frame 4 ran 2 times"]);
});

test("clockOffset is the whole chain's first run less its logged start", () => {
  const ids = { whole: 9 };
  assert.equal(clockOffset(runsOf(9, LANE_FIRST_STATE, [130]), ids, `${startLog(whole)} 100`), 30);
  assert.equal(clockOffset([], ids, `${startLog(whole)} 100`), null);
  assert.equal(runTics(runsOf(9, LANE_FIRST_STATE, [1, 2]).concat(runsOf(8, LANE_FIRST_STATE, [3])), new Set([9]), LANE_FIRST_STATE).length, 2);
});

test("lapFaults judges laps only inside its window, and joinFaults trims each join lane's ends", () => {
  const lane = JOINS[1];
  assert.deepEqual(lapFaults(lane, [10, 11, 13], [11, 12, 13], 11, 20), ["its jfrac mirror's laps are off the server's (tic 12: 1 for 0)"]);
  assert.deepEqual(lapFaults(lane, [10, 11, 13], [11, 13], 11, 20), []);
  const laps = [0, 2, 3, 5, 6, 8, 9, 11, 12, 14];
  const text = laps.map((t) => `${lapLog(lane)} ${t}`).join("\n") + "\n" + laps.map((t) => `${lapLog(JOINS[0])} ${t}`).join("\n");
  const ids = { jwhole: 1, jfrac: 2 };
  const runs = [...runsOf(1, JOIN_E_STATE, laps.map((t) => t + 7)), ...runsOf(2, JOIN_E_STATE, [9, 10, 12, 13, 15, 16, 18, 19])];
  assert.deepEqual(joinFaults(runs, ids, text, 7), []);
  const late = [...runsOf(1, JOIN_E_STATE, laps.map((t) => t + 7)), ...runsOf(2, JOIN_E_STATE, [9, 10, 12, 14, 15, 17, 18, 19])];
  assert.match(joinFaults(late, ids, text, 7)[0], /^its jfrac mirror's laps are off the server's \(tic 13: 0 for 1, tic 14: 1 for 0/);
  assert.deepEqual(joinFaults(runsOf(1, JOIN_E_STATE, [9]), ids, text, 7), ["its jfrac mirror ran no lap"]);
  assert.equal(LOOP_E_STATE, 4);
});

test("serverFaults holds the server to its own lanes and to making no marker", () => {
  const chains = CHAINS.map((l) => `${startLog(l)} 100\n${doneLog(l)} ${100 + chainSpan(l)}`).join("\n");
  const loops = LOOPS.map((l) => Array.from({ length: 80 }, (_, i) => `${lapLog(l)} ${200 + i}`).join("\n")).join("\n");
  const firsts = FIRSTS.map((l) => Array.from({ length: FIRST_COUNT }, (_, i) => `${enterLog(l)} ${300 + i}`).join("\n")).join("\n");
  assert.deepEqual(serverFaults([chains, loops, firsts].join("\n"), []), []);
  const short = chains.replace(`${doneLog(frac)} 130`, `${doneLog(frac)} 140`);
  assert.deepEqual(serverFaults([short, loops, firsts].join("\n"), [{ c: "ZxSubMark_frac_E" }]),
    ["its frac lane took 40 tics, not 30", "it made 1 markers, which only a client makes"]);
});

test("laneIds takes each lane's net id, a set for a first-frame lane, and firstOf a config's first value", () => {
  const rows = [{ c: "ZxSubChainWhole", netid: 4 }, { c: "ZxSubFirstFrac", netid: 7 }, { c: "ZxSubFirstFrac", netid: 9 }, { c: "ZxSubJoinFrac", netid: 0 }];
  const ids = laneIds(rows);
  assert.equal(ids.whole, 4);
  assert.equal(ids.jfrac, 0);
  assert.deepEqual([...ids.ffrac], [7, 9]);
  assert.equal(firstOf("100,100"), 100);
  assert.equal(firstOf(undefined), 0);
  assert.equal(firstOf(5), 5);
});

test("refuseFaults wants a client's sets refused on what the server sends and taken on its own actor, by its last answers", () => {
  assert.deepEqual(refuseFaults("zxsubc refuse 1 1 1\nzxsubc refuse 0 0 1\n"), []);
  assert.deepEqual(refuseFaults("zxsubc refuse 1 0 0"), ["its CLIENTSIDE set on a server lane's actor was taken, not refused",
    "its CLIENTSIDE set on its own actor was refused, not taken"]);
  assert.deepEqual(refuseFaults(undefined), ["its CLIENTSIDE set logged no answers"]);
  assert.equal(SCRIPTS.find((s) => s.number === REFUSE_SCRIPT).flags, 2);
});
