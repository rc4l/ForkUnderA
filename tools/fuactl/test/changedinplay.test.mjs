// [MGOOOOOO] changedinplay's judge, and rooms whose tags and places don't meet.
import test from "node:test";
import assert from "node:assert/strict";
import { CHANGES, MOVING, SAME, idsOf, cellOf, vantageOf, judgeChanges } from "../scenarios/changedinplay.mjs";

const row = (shown, stale, more = {}) => ({ name: "light", shown, stale, ...more });

test("a change passes once the kept picture is the one baked again", () => {
  assert.equal(judgeChanges("x", [row(30, 0.4), row(30, SAME)]).line, "PASS x: all 2 changes show as the level baked again draws them");
});

test("an old look, a change that shows nowhere and a missing capture each fail", () => {
  assert.match(judgeChanges("x", [row(30, 12)]).line, /^FAIL x: light: the picture kept the old look, 12\.0 off the one baked again, of a change of 30\.0$/);
  assert.match(judgeChanges("x", [row(4, 2)]).line, /kept the old look/, "a small change is held to a fifth of itself");
  assert.match(judgeChanges("x", [row(0.2, 0)]).line, /the change shows nowhere even baked again/);
  assert.match(judgeChanges("x", [row(null, 0)]).line, /no capture/);
  assert.equal(judgeChanges("x", [row(30, 12), row(null, 0), row(30, 0)]).failed, 2);
});

test("a sector on its way is held to the picture alone", () => {
  assert.equal(judgeChanges("x", [row(0, 2, { moving: true })]).failed, 0);
  assert.equal(judgeChanges("x", [row(0, 9, { moving: true })]).failed, 1);
});

test("every change has a room and tags of its own, and one made on the way starts a move", () => {
  const all = [...CHANGES, ...MOVING];
  assert.equal(new Set(CHANGES.map((c) => c.name)).size, CHANGES.length);
  assert.equal(new Set(all.map((_, i) => cellOf(i).join())).size, all.length);
  assert.equal(new Set(all.map((c, i) => { const v = vantageOf(i, c.kind); return `${v.x} ${v.y}`; })).size, all.length);
  const ids = all.flatMap((_, i) => Object.values(idsOf(i)));
  assert.equal(new Set(ids).size, ids.length);
  assert.ok(MOVING.every((c) => typeof c.start === "function" && typeof c.words === "function"));
});
