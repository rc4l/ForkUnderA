// [Kaori-Chani] Homing missiles through a cut: what a client's reads say it held and jumped.
import test from "node:test";
import assert from "node:assert/strict";
import { CARRIED, CONFIGS, CUTS, DECORATE, EVERY, HOLD_MOST, SHOTS, SPEED, buildHomingPk3,
  carriedOn, heldIn, heldText } from "../scenarios/nethomingcut.mjs";

const read = (tic, ...xs) => ({ tic, places: new Map(xs.map((x, id) => [id, [x, 0, 0]])) });

test("a missile that keeps its speed is held for none", () => {
  const h = heldIn([read(1, 0), read(2, SPEED), read(5, 4 * SPEED)]);
  assert.deepEqual(h, { tics: 4, held: 0, holds: 0, longest: 0, jumps: [], most: 0 });
});

test("a hold is counted in tics, one unread too, and its jump past the missile's speed", () => {
  const h = heldIn([read(1, 0, 0), read(2, 10, 0), read(3, 10, 0), read(5, 10, 0), read(6, 50, 0)]);
  assert.deepEqual([h.tics, h.held, h.holds, h.longest], [10, 8, 2, 5]);
  assert.deepEqual([h.jumps, h.most], [[40 - SPEED], 40 - SPEED]);
  assert.match(heldText(h), /^8 of 10 tics held in 2 holds, 5 the longest, jumping 30 units on /);
  assert.equal(heldText(heldIn([])), "no missile read");
  assert.match(heldText({ ...h, jumps: [] }),
    /jumping 0 units on average and 0 the most, 30 the most in any read$/);
});

test("a jump is counted for one that flew on, whichever way it went", () => {
  const h = heldIn([read(1, 0, 0), read(2, 10, 10), read(4, 75, -30)]);
  assert.deepEqual([h.held, h.jumps, h.most], [0, [], 65 - (2 * SPEED)]);
});

test("the target makes each missile, which takes it for its tracer, and the cuts lie apart", () => {
  assert.equal(DECORATE.match(/A_SpawnItemEx/g).length, SHOTS);
  assert.match(DECORATE, /A_RearrangePointers\(AAPTR_DEFAULT, AAPTR_DEFAULT, AAPTR_TARGET\)/);
  assert.deepEqual(CUTS, [3, 6, 10, 30]);
  assert.ok(EVERY > Math.max(...CUTS) + 35);
  assert.deepEqual(CONFIGS.map((c) => c.loss), [undefined, undefined, "5", "5"]);
  assert.ok(buildHomingPk3().length > 0);
});

test("a hold is a fault in a cut the carry covers, but for a late frame's", () => {
  assert.ok(CUTS.includes(CARRIED));
  assert.equal(carriedOn(CARRIED, { longest: HOLD_MOST }), true);
  assert.equal(carriedOn(CARRIED, { longest: HOLD_MOST + 1 }), false);
  assert.equal(carriedOn(CARRIED + 1, { longest: 20 }), true);
});
