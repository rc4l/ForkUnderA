// [MGOOOOOO] nethopwads' count of the ways a turning emitter threw.
import test from "node:test";
import assert from "node:assert/strict";
import { WAYS, sparkWays } from "../scenarios/nethopwads.mjs";

const spark = (deg, c = "ZxSpiralSpark") => ({ c, x: 512 + 64 * Math.cos((deg * Math.PI) / 180), y: 512 + 64 * Math.sin((deg * Math.PI) / 180) });
const reads = (degrees, c) => degrees.map((d) => ({ replies: [{ actors: [spark(d, c)] }] }));

test("a turn is told by its twelfths, and the first pack's sparks don't count for the second", () => {
  assert.ok(sparkWays(reads([0, 30, 60, 90, 120, 150, 180, 210, 240]), "ZxSpiralSpark").size >= WAYS);
  assert.equal(sparkWays(reads([0, 0, 360]), "ZxSpiralSpark").size, 1);
  assert.equal(sparkWays(reads([0, 30], "ZxTurnerSpark"), "ZxSpiralSpark").size, 0);
});
