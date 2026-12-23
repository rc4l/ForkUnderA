import test from "node:test";
import assert from "node:assert/strict";
import { BLOCK_TAG, PANE_ID, DROP, PANE_LINE, buildBlendMovesWad, judgeBlendMoves, paneTopOf, rebuildsOf } from "../scenarios/blendmoves.mjs";

test("the pane is the block's west line, half alpha, in the tagged block", () => {
  const text = buildBlendMovesWad().toString("latin1");
  assert.match(text, /alpha = 0\.5/);
  assert.match(text, new RegExp(`id = ${BLOCK_TAG};`));
  assert.match(text, new RegExp(`id = ${PANE_ID};`));
  assert.ok(text.includes("BRICK1"));
  assert.equal(PANE_LINE, 4);
});

test("the readers take fua_dg_dynstats' rebuilds and fua_line_mesh's lowest top", () => {
  assert.equal(rebuildsOf("geometry: 12 scene rebuilds since load, last dirty"), 12);
  assert.equal(rebuildsOf("nothing"), null);
  assert.equal(paneTopOf("   piece 0: range 1+6, x 1.0..2.0, y 3.0..4.0, z 0.0..192.0, band light -1\n   piece 1: range 7+6, x 1..2, y 3..4, z -8.0..64.0"), 64);
  assert.equal(paneTopOf("line 4 has no segs"), null);
});

test("the verdict wants the drop and no rebuild", () => {
  const ok = { topBefore: 192, topAfter: 192 - DROP, rebuildsBefore: 1, rebuildsAfter: 1, rebuildsToggled: 1 };
  assert.equal(judgeBlendMoves("x", ok).failed, 0);
  assert.match(judgeBlendMoves("x", { ...ok, rebuildsAfter: 60 }).line, /rebuilt 59 times/);
  assert.match(judgeBlendMoves("x", { ...ok, topAfter: 192 }).line, /not down by/);
  assert.match(judgeBlendMoves("x", { ...ok, topBefore: null }).line, /no pane/);
  assert.match(judgeBlendMoves("x", { ...ok, rebuildsBefore: null }).line, /no rebuild count/);
  assert.match(judgeBlendMoves("x", { ...ok, rebuildsToggled: 3 }).line, /rebuilt 2 times while the pane turned solid/);
  assert.match(judgeBlendMoves("x", { ...ok, rebuildsToggled: null }).line, /after the pane changed pass/);
});
