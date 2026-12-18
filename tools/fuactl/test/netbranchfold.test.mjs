// [Kaori-Chani] The branch-fold scenario: its map, scripts and configs, and the judges of the
// server's switches and of how much of each switch's move a machine drew.
import test from "node:test";
import assert from "node:assert/strict";
import { PCD } from "../src/acs.mjs";
import { SNAP_SERVER_CVARS } from "../src/netplay.mjs";
import { STEPPER, STEPPER_ED, STEPPER_TID, WALK_SPRITE, MARK_SPRITE, STEPPER_X, STEPPER_Y, START_Y,
  START_XS, FIRST, CYCLE, MARK_TICS, SETTLE, COVER, MIN_JUMP, MAX_JUMP, MIN_TRIALS, READ_TICS,
  FILLER, FILLER_ED, CROWD_XS, CROWD_YS, MAXBYTES, FILLER_SPEED, FILLER_LEG,
  STRINGS, DECORATE, CONFIGS, stepScript, switchScript, buildFoldMap, buildFoldPk3, stepperIn,
  switchesIn, trialsOf, serverFaults, trialFaults } from "../scenarios/netbranchfold.mjs";

const walk = (x, extra = {}) => [{ c: STEPPER, x, sprite: `${WALK_SPRITE}A`, ...extra }];
const mark = (x, extra = {}) => [{ c: STEPPER, x, sprite: `${MARK_SPRITE}A`, ...extra }];

test("the stepper stands south of every start, the starts facing north past the near cone", () => {
  const things = buildFoldMap().things;
  const stepper = things.filter((t) => t.type === STEPPER_ED);
  assert.deepEqual(stepper.map((t) => [t.x, t.y, t.id]), [[STEPPER_X, STEPPER_Y, STEPPER_TID]]);
  const starts = things.filter((t) => (t.type >= 1) && (t.type <= 4));
  assert.equal(starts.length, START_XS.length);
  for (const s of starts) {
    assert.equal(s.angle, 90);
    assert.equal(s.y, START_Y);
    assert.ok(Math.hypot(s.x - STEPPER_X, s.y - STEPPER_Y) > 1024 + 512, "past the near cone");
    assert.ok(Math.hypot(s.x - STEPPER_X, s.y - STEPPER_Y) < 4096 - 1024, "inside the cull");
  }
  assert.ok(buildFoldPk3().toString("latin1").includes("maps/MAP01.wad"));
  assert.match(DECORATE, new RegExp(`Mark:\\s+${MARK_SPRITE} A -1`));
  assert.match(DECORATE, /\+NOGRAVITY/);
});

test("the crowd stands in every start's near cone, moving in step, and outspends MAXBYTES", () => {
  const crowd = buildFoldMap().things.filter((t) => t.type === FILLER_ED);
  assert.equal(crowd.length, CROWD_XS.length * CROWD_YS.length);
  for (const s of START_XS) {
    for (const f of crowd) {
      assert.ok(Math.hypot(f.x - s, f.y - START_Y) + FILLER_SPEED * FILLER_LEG < 1024 - 128);
    }
  }
  assert.ok(Math.min(...CROWD_YS) - STEPPER_Y > 1024, "far from the stepper's lane");
  assert.ok(CROWD_XS[1] - CROWD_XS[0] > 2 * 8, "neighbours never touch");
  assert.ok(Math.max(...CROWD_XS) + FILLER_SPEED * FILLER_LEG < 2048 - 64, "inside the room");
  assert.ok(crowd.length * 6 > 2 * MAXBYTES, "an id gap, a mask and two 2-byte axes, twice over");
  assert.match(DECORATE, new RegExp(`Actor ${FILLER} ${FILLER_ED}`));
  const leg = `TROO ${"A".repeat(FILLER_LEG)} 1 A_ChangeVelocity`;
  assert.ok(DECORATE.includes(`${leg}(${FILLER_SPEED}, 0, 0, CVF_REPLACE)`));
  assert.ok(DECORATE.includes(`A_ChangeVelocity(${-FILLER_SPEED}, 0, 0, CVF_REPLACE)`));
});

test("the step script moves the stepper a unit east every tic, never pausing", () => {
  const code = stepScript(0);
  const set = code.indexOf(PCD.SETACTORPOSITION);
  assert.ok(code.slice(0, set).includes(65536) && code.slice(0, set).includes(PCD.ADD));
  assert.deepEqual(code.slice(set, set + 4), [PCD.SETACTORPOSITION, PCD.DROP, PCD.DELAYDIRECT, 1]);
  assert.equal(code.filter((w, i) => w === PCD.DELAYDIRECT && i > 0).length, 1);
  assert.deepEqual(code.slice(-2), [PCD.GOTO, 8]);
  assert.deepEqual(stepScript(10).slice(-2), [PCD.GOTO, 48], "its jump lands in its own code");
});

test("the switch script waits FIRST, then switches to Mark and back every CYCLE tics", () => {
  const code = switchScript(0);
  assert.deepEqual(code.slice(0, 2), [PCD.DELAYDIRECT, FIRST]);
  const states = code.filter((w) => w === PCD.SETACTORSTATE).length;
  assert.equal(states, 2);
  const delays = code.map((w, i) => (w === PCD.DELAYDIRECT ? code[i + 1] : null))
    .filter((d) => d !== null);
  assert.deepEqual(delays, [FIRST, MARK_TICS, CYCLE - MARK_TICS]);
  assert.deepEqual(STRINGS, ["Mark", "Spawn"]);
  assert.ok(FIRST > 70, "a refresh lands after the first move's teleport");
  assert.ok(SETTLE < MARK_TICS, "a switch's move is read before the switch back");
  assert.ok(READ_TICS >= FIRST + 6 * CYCLE + SETTLE);
});

test("the configs are level 3 at MAXBYTES, at the default smoothing and all smoothed", () => {
  assert.deepEqual(CONFIGS.map((c) => c.name), ["snap3", "snap3stepped"]);
  for (const c of CONFIGS) {
    assert.equal(c.serverCvars.fua_snap_nolegacy, 3);
    assert.equal(c.serverCvars.fua_snap_maxbytes, MAXBYTES);
    assert.equal(c.serverCvars.fua_snap, SNAP_SERVER_CVARS.fua_snap);
    assert.deepEqual([c.players, c.observers], [1, 1]);
  }
  assert.equal(CONFIGS[0].clientCvars, undefined);
  assert.deepEqual(CONFIGS[1].clientCvars, { fua_csnap_smooth_entities: 2 });
});

test("a machine's stepper is its mirror where it has one, else its own row", () => {
  const own = walk(1)[0];
  const mirror = { ...walk(2)[0], mirror: 1 };
  assert.equal(stepperIn([{ c: "Other", x: 9 }, own, mirror]), mirror);
  assert.equal(stepperIn([own]), own);
  assert.equal(stepperIn([]), null);
  assert.equal(stepperIn(undefined), null);
});

test("a switch is a read showing Mark after one showing the walk", () => {
  const reads = [walk(0), walk(1), mark(2), mark(3), walk(4), [], mark(6), walk(7), mark(8)];
  assert.deepEqual(switchesIn(reads), [2, 8]);
});

test("a trial is the share of the server's x drawn SETTLE reads after the switch", () => {
  const reads = [walk(100), walk(100), mark(100)];
  for (let i = 0; i < SETTLE; i++) reads.push(mark(100 + 5 * (i + 1)));
  const [t] = trialsOf(reads, [140]);
  assert.equal(t.jump, 40);
  assert.equal(t.cover, (5 * SETTLE) / 40);
  assert.deepEqual(trialsOf([walk(0), mark(0)], [10]), [{ k: 0, jump: 10, cover: null }]);
  assert.deepEqual(trialsOf(reads, []), []);
});

test("the server must switch often enough, a cycle's move apart", () => {
  const xs = Array.from({ length: MIN_TRIALS + 2 }, (_, k) => 300 + k * CYCLE);
  assert.deepEqual(serverFaults(xs), []);
  assert.match(serverFaults(xs.slice(0, 2))[0], /switched 2 times/);
  const skipped = [0, 1, 3, 4, 5].map((k) => 300 + k * CYCLE);
  assert.match(serverFaults(skipped)[0], /moved 106 units between switches/);
});

test("a jump drawn under COVER fails, and too few jumps leave the fixture invalid", () => {
  const good = { cover: 1, jump: 40 };
  const trials = [0, 1, 2].map((k) => ({ ...good, k }));
  assert.deepEqual(trialFaults(trials), []);
  const held = [...trials, { k: 3, cover: 0.2, jump: 50 }];
  assert.deepEqual(trialFaults(held), [`switch 4 drew 20% of a 50.0-unit jump ${SETTLE} tics after `
    + `its frame showed, under ${COVER * 100}%`]);
  const small = [{ k: 0, cover: 0, jump: MIN_JUMP - 1 }, { k: 1, cover: 0, jump: MAX_JUMP + 1 },
    { k: 2, cover: null, jump: 40 }];
  assert.match(trialFaults(small)[0], /only 0 switches jumped/);
  assert.match(trialFaults(small)[0], /the crowd did not hold its records back/);
});
