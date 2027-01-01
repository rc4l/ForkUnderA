// [MGOOOOOO] netlevel3movers' turns of a crusher and the share of tics it stood elsewhere.
import test from "node:test";
import assert from "node:assert/strict";
import { turnsOf, apartShare, DELAY } from "../scenarios/netlevel3movers.mjs";

const run = (heights, from = 0) => heights.map((ceiling, i) => ({ tic: from + i, ceiling }));

test("a turn is the first step the other way, whatever stood still before it", () => {
  assert.deepEqual(turnsOf(run([128, 120, 112, 112, 120, 128, 120])), [{ tic: 4, way: 1 }, { tic: 6, way: -1 }]);
  assert.deepEqual(turnsOf(run([128, 120, 112])), []);
  assert.deepEqual(turnsOf(run([128, 128])), []);
});

test("a client a few tics behind the server is with it, and one standing elsewhere isn't", () => {
  const way = Array.from({ length: 40 }, (_, i) => 128 - 4 * (i % 20));
  assert.equal(apartShare(run([...Array(3).fill(way[0]), ...way], 10), run(way)), 0);
  assert.equal(apartShare(run(way.map(() => 400), 10), run(way)), 1);
});

// [MGOOOOOO] Compared a round off, as from a small step back taken for its first turn, the best delay would hide it.
test("a crusher half a round out of step is apart, whatever its first step", () => {
  const half = 28, at = (i) => 128 - 4 * Math.abs((((i % (2 * half)) + 2 * half) % (2 * half)) - half);
  const heights = (from) => Array.from({ length: 400 }, (_, i) => at(i + from));
  assert.ok(DELAY < half);
  assert.equal(apartShare(run(heights(0), 50), run(heights(0))), 0);
  assert.ok(apartShare(run(heights(half), 50), run(heights(0))) > 0.1);
  const jolted = heights(0); jolted[2] += 6;
  assert.equal(apartShare(run(jolted, 50), run(heights(0))), 0);
});
