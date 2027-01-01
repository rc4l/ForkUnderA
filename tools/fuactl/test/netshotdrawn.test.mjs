// [MGOOOOOO] netshotdrawn's distance between the body a shot was judged by and the one drawn.
import test from "node:test";
import assert from "node:assert/strict";
import { shotsOff } from "../scenarios/netshotdrawn.mjs";

const drawn = (tic, x, px) => ({ tic, replies: [{ actors: [{ player: 1, mirror: 1, x, y: 0, px, py: 0 }] }] });
const at = (n, x) => ({ n, players: [{ p: 1, x, y: 0 }] });

test("a shot judged where the picture stood is off by nothing, part of a tic back as it was told", () => {
  const [r] = shotsOff([at(1, 100)], [{ n: 1, tic: 5, back: 0.5 }], [drawn(5, 110, 90)], 1);
  assert.deepEqual([r.off, r.apart, r.run], [0, 0, 20]);
});

test("one judged ahead of the picture is off along the run", () => {
  const [r] = shotsOff([at(1, 113)], [{ n: 1, tic: 5, back: 0 }], [drawn(5, 110, 90)], 1);
  assert.deepEqual([r.off, r.apart], [3, 3]);
  assert.equal(shotsOff([at(1, 94)], [{ n: 1, tic: 5, back: 0 }], [drawn(5, 110, 90)], 1)[0].off, -16);
});

test("a frame more than a tic back is looked up in the tic it showed", () => {
  const reads = [drawn(4, 90, 80), drawn(5, 110, 90)];
  assert.deepEqual(shotsOff([at(1, 85)], [{ n: 1, tic: 5, back: 1.5 }], reads, 1).map((r) => [r.off, r.run]), [[0, 10]]);
  assert.equal(shotsOff([at(1, 90)], [{ n: 1, tic: 5, back: 1 }], reads, 1)[0].off, 0);
  assert.deepEqual(shotsOff([at(1, 85)], [{ n: 1, tic: 5, back: 1.5 }], reads.slice(1), 1), []);
});

test("a target that stood still, an unread tic and an unknown shot are left out", () => {
  assert.deepEqual(shotsOff([at(1, 100)], [{ n: 1, tic: 5 }], [drawn(5, 110, 110)], 1), []);
  assert.deepEqual(shotsOff([at(1, 100)], [{ n: 1, tic: 6 }], [drawn(5, 110, 90)], 1), []);
  assert.deepEqual(shotsOff([at(2, 100)], [{ n: 1, tic: 5 }], [drawn(5, 110, 90)], 1), []);
});
