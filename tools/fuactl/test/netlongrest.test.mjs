// [Kaori-Chani] The long-rest lane: its frames outlast a rest, and its judge tells a mirror that
// acted off its tic, a walk into the post, a rider off the lift and a rest that differed.
import test from "node:test";
import assert from "node:assert/strict";
import { ACT, CONFIGS, DECORATE, FACING, KINDS, LONG, RISE, RIDER, SET_EVERY, STOP_Y,
  buildLongRestPk3, markFaults, marksOf, restFaults, restsOf, riderFaults, turnFaults, walkFaults }
  from "../scenarios/netlongrest.mjs";

const [plain] = KINDS, script = KINDS.find((c) => c.set === "client");

test("every monster stands longer than the longest rest before it acts", () => {
  assert.ok(LONG > 64);
  assert.ok(SET_EVERY - ACT > 64);
  assert.deepEqual(KINDS.map((c) => c.every), [90, 180, 90, SET_EVERY, SET_EVERY]);
  assert.match(DECORATE, /fua_AnimSpeed "\*", 0\.5[^}]*TROO A 89\n/);
  assert.match(DECORATE, /fua_AnimSpeed "\*", 2[^}]*TROO A 178\n/);
  assert.ok(buildLongRestPk3().length > 1000);
});

test("marks a frame's length apart pass, and one that came early or late is told", () => {
  assert.deepEqual(marksOf("zxmark 0 91\nzxmark 1 95\nzxmark 0 181", 0), [91, 181]);
  assert.deepEqual(markFaults([10, 100, 196, 281], [], plain, 3), []);
  assert.match(markFaults([10, 100, 150, 240], [], plain, 3)[0], /acted -40 tics off its 90/);
  assert.match(markFaults([10], [], plain, 3)[0], /acted 1 times/);
});

test("a client script's set is judged by the tics to its mark, the last set's left out", () => {
  const sets = [100, 250, 400];
  assert.deepEqual(markFaults([141, 291], sets, script, 2), []);
  assert.match(markFaults([105, 255], sets, script, 2)[0],
    /acted -35, -35 tics off the 40 after its client's script/);
});

test("a walk ends touching the post, neither short of it nor inside it", () => {
  const at = (y) => y * 65536;
  assert.deepEqual(walkFaults([at(128), at(STOP_Y)]), []);
  assert.match(walkFaults([at(128), at(900)])[0], /never reached/);
  assert.match(walkFaults([at(128), at(STOP_Y + 9)])[0], /9\.0 units into/);
});

test("a turn by a handle is undone by the next visit, and one that stays is told", () => {
  assert.deepEqual(turnFaults([FACING, FACING, FACING]), []);
  assert.match(turnFaults([FACING, FACING / 3, FACING])[0], /1 of 3 turns by a handle stayed/);
  assert.match(turnFaults([])[0], /0 times/);
});

test("riders are judged on the way up and at the top", () => {
  const two = (z) => [{ c: RIDER, z }, { c: RIDER, z }];
  assert.deepEqual(riderFaults([[two(20), two(16)], [two(RISE), two(RISE)]], 10), []);
  assert.match(riderFaults([[two(40), two(0)], [two(RISE), two(RISE)]], 10)[0], /40\.0 units/);
  assert.match(riderFaults([[two(RISE), two(0)]], 10)[0], /stand at 0, 0/);
  assert.match(riderFaults([[two(0), two(0)]], 10)[0], /never rose/);
});

test("the rests line is read, and a lane with no rest or a rest that differed fails", () => {
  const line = (n, c, d, why = "") => `[snap] rests: ${n} visits passed over, 3 resting now, 2 `
    + `woken early, 0 kept up by a model's blend | restcheck ${c} checked, ${d} differed${why}\n`;
  const good = restsOf(line(100, 5, 0) + line(50, 4, 0));
  assert.deepEqual([good.skipped, good.checked, good.differed], [150, 9, 0]);
  assert.deepEqual(restFaults(good, true), []);
  assert.match(restFaults(restsOf(""), false)[0], /no mirror of its rested/);
  assert.match(restFaults(restsOf(line(9, 0, 0)), true)[0], /no rest of its was checked/);
  assert.match(restFaults(restsOf(line(9, 4, 1, " (ZxRest0: tics)")), true)[0],
    /1 of 4 rests checked differed \(ZxRest0: tics\)/);
  assert.deepEqual(CONFIGS.map((c) => !!c.check), [false, true, false]);
});
