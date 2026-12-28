// [Kaori-Chani] The walk through a dead barrel's place: its map and scripts, and the judge of a
// walk's steps and of the record being held through it.
import test from "node:test";
import assert from "node:assert/strict";
import { SNAP_SERVER_CVARS, LEGACY_SERVER_CVARS } from "../src/netplay.mjs";
import { BARREL, BARREL_Y, REACH, KILL_SHORT, WALK_PING, SLOW_PING, SEE_TICS, START_Y, TAG,
  BARREL_HEIGHT, DECORATE, seeCode, killCode, buildGoneWalkPk3, walkOf, crossingOf, walkFaults,
  heldThrough, CONFIGS } from "../scenarios/netgonewalk.mjs";

const STEP = 8.3;
// [Kaori-Chani] A walk from the start at STEP a tic, stopped for `held` tics as it touches.
const walk = (held = 0) => {
  const rows = [];
  let y = START_Y;
  for (let t = 0, left = held; t < SEE_TICS; t++) {
    rows.push({ t, y });
    if ((y + STEP > BARREL_Y - REACH) && (left > 0)) left--;
    else y += STEP;
  }
  return rows;
};

test("the barrel is solid, and its Death is zero-tic states and then Stop", () => {
  assert.match(DECORATE, new RegExp(`Actor ${BARREL}\\s*{\\s*\\+SOLID\\s*\\+SHOOTABLE`));
  assert.ok(DECORATE.includes(`Height ${BARREL_HEIGHT}\n`));
  assert.ok(BARREL_HEIGHT / 4 > 24, "its death's height is past a step up");
  assert.match(DECORATE, /Death:\n    TNT1 A 0 A_SpawnItemEx.*SXF_CLIENTSIDE\)\n    Stop/);
  assert.ok(buildGoneWalkPk3().toString("latin1").includes("decorate.txt"));
  for (const code of [seeCode(0), killCode(0)])
    assert.ok(code.every((w) => Number.isInteger(w)), "every jump is resolved");
});

test("the walk reaches the place while the record is held, and passes it in time", () => {
  const tics = (KILL_SHORT + 2 * REACH) / STEP, held = Math.min(35, (SLOW_PING / 1000) * 35 + 4);
  assert.ok(tics < held - 6, `${tics} tics of the ${held} it is held`);
  assert.ok((BARREL_Y + 2 * REACH - START_Y) / STEP < SEE_TICS - 60);
  assert.deepEqual(CONFIGS.map((c) => c.name), ["legacy", "snap3"]);
  assert.deepEqual(CONFIGS.map((c) => c.serverCvars), [LEGACY_SERVER_CVARS,
    { ...SNAP_SERVER_CVARS, fua_snap_nolegacy: 3 }]);
  for (const c of CONFIGS) assert.equal(c.lag, `${WALK_PING},${SLOW_PING}`);
});

test("a walk's log gives its steps, and a stop at the place is a fault", () => {
  assert.deepEqual(walkOf(`x\n${TAG}12 65536\n${TAG}13 -32768\n`), [{ t: 12, y: 1 },
    { t: 13, y: -0.5 }]);
  const free = crossingOf(walk()), stopped = crossingOf(walk(5));
  assert.ok(Math.abs(free.usual - STEP) < 0.01);
  assert.deepEqual(walkFaults(free, "c"), []);
  assert.equal(stopped.held, 5);
  assert.match(walkFaults(stopped, "c")[0], /^c was held up on 5 of \d+ tics/);
  assert.deepEqual(walkFaults(stopped, "s", true), []);
  const never = crossingOf(walk(SEE_TICS));
  assert.match(walkFaults(never, "c")[0], /^c never got past the barrel's place$/);
  assert.match(walkFaults(never, "s", true)[0], /fixture is invalid/);
  assert.match(walkFaults(crossingOf([]), "c")[0], /walked at 0.0/);
});

test("the barrel must be held while the player is in its place", () => {
  const read = (y, barrel) => ({ replies: [{ actors: [{ player: 0, y },
    { player: 0, y: 0, mirror: true }, ...(barrel ? [{ c: BARREL, y: BARREL_Y }] : [])] }] });
  assert.equal(heldThrough([read(BARREL_Y - 20, true), read(BARREL_Y - 5, true),
    read(BARREL_Y + 40, false)], 0), true);
  assert.equal(heldThrough([read(BARREL_Y - 20, true), read(BARREL_Y - 5, false)], 0), false);
  assert.equal(heldThrough([read(100, true)], 0), false);
  assert.equal(heldThrough([{ replies: [null] }], 0), false);
});
