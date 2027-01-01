// [MGOOOOOO] netravenfx's count of a subject's pieces about its own place.
import test from "node:test";
import assert from "node:assert/strict";
import { SUBJECTS, placeOf, mostOf } from "../scenarios/netravenfx.mjs";

test("the most pieces of its own kind near it at once", () => {
  const i = SUBJECTS.findIndex((s) => s.says === "a broken pot"), { x, y } = placeOf(i);
  const bit = (dx, c = "PotteryBit") => ({ c, x: x + dx, y });
  assert.equal(mostOf([[bit(0)], [bit(1), bit(2), bit(-3)], [bit(5)]], i), 3);
  assert.equal(mostOf([[bit(5000), bit(0, "Pottery1")]], i), 0);
  assert.equal(mostOf([], i), 0);
});

test("no two subjects share a place", () => {
  assert.equal(new Set(SUBJECTS.map((_, i) => Object.values(placeOf(i)).join())).size, SUBJECTS.length);
});
