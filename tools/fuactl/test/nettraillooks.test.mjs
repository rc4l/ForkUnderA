// [MGOOOOOO] nettraillooks' puffs, held to the look of the one that throws them.
import test from "node:test";
import assert from "node:assert/strict";
import { sortPuffs } from "../scenarios/nettraillooks.mjs";

test("a puff in another colour, style or alpha than its thrower's is wrong", () => {
  const dyer = { tr: 7, style: 2, alpha: 0.5 }, puff = { c: "ZxPuff", ...dyer };
  assert.deepEqual(sortPuffs([puff, { ...puff, alpha: 0.51 }, { ...puff, tr: 0 }, { ...puff, style: 1 }, { ...puff, alpha: 1 }, { ...puff, c: "ZxDyer", tr: 0 }], dyer), { all: 5, wrong: 3 });
  assert.deepEqual(sortPuffs([{ c: "ZxPuff" }], {}), { all: 1, wrong: 0 });
});
