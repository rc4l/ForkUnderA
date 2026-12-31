// [Kaori-Chani] Homing missiles through a cut: what a client's reads say it held and jumped.
import test from "node:test";
import assert from "node:assert/strict";
import { CONFIGS, CUTS, DECORATE, EVERY, HOLD_MOST, LEAD, SHOTS, SPEED, buildHomingPk3, carriedOn,
  heldIn, heldText } from "../scenarios/nethomingcut.mjs";

const read = (tic, ...xs) => ({ tic, places: new Map(xs.map((x, id) => [id, [x, 0, 0]])) });

test("a missile that keeps its speed is held for none and jumps nowhere", () => {
  const h = heldIn([0, 1, 4].map((k) => read(LEAD + k, SPEED * k)));
  assert.deepEqual(h, { tics: 4, held: 0, holds: 0, longest: 0, jumps: [] });
  const cut = heldIn([0, LEAD, LEAD + 1, LEAD + 4].map((k) => read(k, SPEED * k)));
  assert.deepEqual([cut.held, cut.jumps], [0, [0]]);
});

test("a hold is counted in tics, one unread too", () => {
  const h = heldIn([read(1, 0, 0), read(2, 10, 0), read(3, 10, 0), read(5, 10, 0), read(6, 50, 0)]);
  assert.deepEqual([h.tics, h.held, h.holds, h.longest], [10, 8, 2, 5]);
  assert.match(heldText(h), /^8 of 10 tics held in 2 holds, 5 the longest, jumping 0 units /);
  assert.equal(heldText(heldIn([])), "no missile read");
});

test("a jump is told by missile and cut, held first or not, whichever way it went", () => {
  const flown = (jump) => Array.from({ length: LEAD + EVERY + 20 }, (_, k) => read(k,
    (SPEED * k) + (k >= LEAD + 10 ? jump : 0), SPEED * k));
  assert.deepEqual(heldIn(flown(-40)).jumps, [0, 0, 0, 40]);
  assert.deepEqual(heldIn(flown(25)).jumps, [0, 0, 0, 25]);
  assert.match(heldText(heldIn(flown(25))), /jumping 0 units typically and 25 at most$/);
  const held = heldIn([read(0, 0), read(LEAD, SPEED * LEAD), read(LEAD + 2, SPEED * LEAD),
    read(LEAD + 3, (SPEED * LEAD) + 30)]);
  assert.deepEqual([held.longest, held.jumps], [2, [30]]);
});

test("the target makes each missile, which takes it for its tracer, and the cuts lie apart", () => {
  assert.equal(DECORATE.match(/A_SpawnItemEx/g).length, SHOTS);
  assert.match(DECORATE, /A_RearrangePointers\(AAPTR_DEFAULT, AAPTR_DEFAULT, AAPTR_TARGET\)/);
  assert.deepEqual(CUTS, [3, 6, 10, 30]);
  assert.ok(EVERY > Math.max(...CUTS) + 35);
  assert.deepEqual(CONFIGS.map((c) => c.loss), [undefined, undefined, "5", "5"]);
  assert.ok(buildHomingPk3().length > 0);
});

test("a hold is a fault but for a late frame's", () => {
  assert.equal(carriedOn({ longest: HOLD_MOST }), true);
  assert.equal(carriedOn({ longest: HOLD_MOST + 1 }), false);
});
