// [MGOOOOOO] resetkillfloor's two monsters: the one over the deadly floor dies each round, the other never.
import test from "node:test";
import assert from "node:assert/strict";
import { STATUE, STATUES, judgeStatues } from "../scenarios/resetkillfloor.mjs";

const at = (k, health = 100) => ({ c: STATUE, x: STATUES[k].x, health });

test("only the monster on the plain floor lives", () => {
  assert.deepEqual(judgeStatues([at(1)], "in round 2"), []);
  assert.deepEqual(judgeStatues([at(0, -5), at(1)], "in round 2"), []);
  assert.deepEqual(judgeStatues([at(0), at(1)], "in round 2"), ["in round 2, the monster on the kill-monsters floor lives"]);
  assert.deepEqual(judgeStatues([], "in round 2"), ["in round 2, the monster on the plain floor is dead"]);
  assert.deepEqual(judgeStatues([{ ...at(1), c: "DoomImp" }], "at first"), ["at first, the monster on the plain floor is dead"]);
});
