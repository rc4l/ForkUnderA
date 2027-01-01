// [Doruk-Aksoy] The mirror loops scenario: each lane's loop and its end, and the judge of each client's marks.
import test from "node:test";
import assert from "node:assert/strict";
import { LANES, MARK, PASSES, FREEZE_AT, FREEZE_TICS, SLOW_US, ROOM, LANE_X, LOOPING, STRINGS, scriptsOf, CONFIGS, DECORATE, decorateOf, delayOf, wantOf, endLog, ended, marksOf, serverFaults,
  clientFaults, loopDrawFaults, lostText, buildLoopsPk3 } from "../scenarios/netmirrorloops.mjs";

const lane = (name) => LANES.find((l) => l.name === name);
const marks = (l, n) => Array.from({ length: n }, () => ({ c: MARK, x: LANE_X, y: l.y }));
const good = () => LANES.flatMap((l) => marks(l, wantOf(l)));
const ends = LANES.map(endLog).join("\n");

test("every loop but the chain's goes back by a jump naming its label, and ends inside its last pass", () => {
  for (const l of LANES) {
    assert.equal(decorateOf(l).includes(`"${LOOPING}")`), l.name !== "chain", l.name);
    // [Doruk-Aksoy] A Goto after a Loop would take its place.
    assert.equal(decorateOf(l).includes("Loop\n    Goto"), false, l.name);
    for (const late of [0, 1])
      assert.ok(delayOf(l) + late > l.lap * (PASSES - 1) && delayOf(l) + late < l.lap * PASSES, l.name);
    // [Doruk-Aksoy] And the freezer stops it inside its loop.
    assert.ok(FREEZE_AT > 1 && FREEZE_AT + 1 < l.lap * (PASSES - 1), l.name);
    assert.equal(delayOf(l, FREEZE_TICS), delayOf(l) + FREEZE_TICS);
  }
  // [Doruk-Aksoy] The freeze passes the age cap, over 4 seconds, and is over before the freezer's last 128 tics blink.
  assert.ok(FREEZE_TICS > 140 && DECORATE.includes(`Powerup.Duration ${8 * FREEZE_TICS}`));
  assert.equal(scriptsOf(FREEZE_TICS).length, scriptsOf().length + 1);
  assert.deepEqual(CONFIGS.filter((c) => c.frozen).map((c) => c.maps), [["MAP02"]]);
  // [Doruk-Aksoy] Every lane inside the room, and none in reach of the next one's marks.
  assert.ok(LANES.every((l, k) => l.y > 32 && l.y < ROOM[1] - 32 && (!k || l.y - LANES[k - 1].y > 64)));
  assert.ok(decorateOf(lane("rest")).includes("BAL1 C -1"));
  assert.ok(decorateOf(lane("random")).includes(`A_GiveInventory("NmlTicket", ${PASSES})`));
  assert.ok(!decorateOf(lane("random")).includes("NmlStart_random"));
  assert.equal(new Set(LANES.map(endLog)).size, LANES.length);
  assert.equal(STRINGS.length, 3 + 2 * LANES.length);
  assert.equal(scriptsOf().length, 1 + LANES.length);
  assert.ok(DECORATE.includes("actor NmlFrozen"));
  assert.ok(buildLoopsPk3().toString("latin1").includes("decorate.txt"));
  assert.ok(CONFIGS.every((c) => c.serverCvars.fua_snap_nolegacy === 3));
  // [Doruk-Aksoy] A slow client's frame takes over one tic and under two, and is held to every mark, on two lanes whose passes begin with a frame of one tic.
  assert.ok(SLOW_US > 1e6 / 35 && SLOW_US < 2e6 / 35);
  assert.deepEqual(CONFIGS.filter((c) => c.slow).map((c) => [c.name, c.lossy, c.clientCvars.fua_client_gamethread]), [["snap3slow", undefined, 0], ["snap3slowthreaded", undefined, 1]]);
  for (const name of ["ticks", "looks"]) assert.match(lane(name).loop[0], /^BAL1 A+ 1 /);
});

test("a client's draws are judged where nothing moves its walk, a missed count picking unlike the server", () => {
  const server = [0, 1, 2].map((call) => ({ id: 7, tic: 20, call, pick: call }));
  assert.deepEqual(loopDrawFaults(server, server), []);
  const low = [{ id: 7, tic: 20, call: 0, pick: 2 }];
  assert.equal(loopDrawFaults(low, server, {}).length, 1);
  assert.deepEqual(loopDrawFaults(low, server, { lossy: true }), []);
  assert.deepEqual(loopDrawFaults(low, server, { frozen: FREEZE_TICS }), []);
});

test("the server passes with every loop ended, and each thing wrong is a fault", () => {
  assert.deepEqual(serverFaults(ends, []), []);
  assert.equal(ended(undefined, lane("zero")), false);
  assert.equal(serverFaults("", undefined).length, LANES.length);
  assert.deepEqual(serverFaults(ends, marks(lane("zero"), 2)), [`it made 2 ${MARK}, which only a client makes`]);
});

test("a client passes with each pass's marks, and a lost or doubled one is a fault", () => {
  assert.deepEqual(clientFaults(good()), []);
  assert.equal(marksOf(undefined, lane("zero")), 0);
  const without = (n) => [...good().filter((r) => r.y !== lane("ticks").y), ...marks(lane("ticks"), n)];
  assert.deepEqual(clientFaults(without(57)), ["its ticks loop made 57 of 60 marks"]);
  assert.deepEqual(clientFaults(without(57), { lossy: true }), []);
  assert.deepEqual(clientFaults(without(61), { lossy: true }), ["its ticks loop made 61 of 60 marks"]);
  assert.deepEqual(clientFaults(without(59), { frozen: FREEZE_TICS }), []);
  assert.equal(clientFaults(without(58), { frozen: FREEZE_TICS }).length, 1);
  assert.equal(clientFaults(without(59)).length, 1);
  const spent = (n) => good().filter((r) => r.y !== lane("random").y).concat(marks(lane("random"), n));
  assert.deepEqual(clientFaults(spent(19)), []);
  assert.deepEqual(clientFaults(spent(18)), ["its random loop made 18 of 20 marks"]);
  const all = good().length;
  assert.equal(lostText(good()), `0 of ${all} marks lost`);
  assert.equal(lostText(without(57)), `3 of ${all} marks lost (ticks 3)`);
});
