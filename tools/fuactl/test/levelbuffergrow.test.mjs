import { test } from "node:test";
import assert from "node:assert/strict";
import { madeCount, srbCounts, judgeLevelBufferGrow, LAYER_ROW, ROW_CEILING } from "../scenarios/levelbuffergrow.mjs";

const REPORT = `2756 GPU objects made in play
  buffer   2607  frame 43     fua material layer row
  buffer      1  frame 43     fua 2D VB
  texture     1  frame 43     unnamed 9x7 translated 7
`;

test("the made-in-play report gives an object's count by kind and name, 0 where it is not listed", () => {
  assert.equal(madeCount(REPORT, "buffer", LAYER_ROW), 2607);
  assert.equal(madeCount(REPORT, "buffer", "fua 2D VB"), 1);
  assert.equal(madeCount(REPORT, "texture", LAYER_ROW), 0);
  assert.equal(madeCount("0 GPU objects made in play\r\n", "buffer", LAYER_ROW), 0);
  assert.equal(madeCount(undefined, "buffer", LAYER_ROW), 0);
});

test("fua_dg_srbcost's bindings and rows are read, NaN for a line it does not print", () => {
  assert.deepEqual(srbCounts("material SRBs live: 7 cached + 0 batch = 7\r\nmaterial layer rows live: 1\r\n"), { bindings: 7, rows: 1 });
  const old = srbCounts("material SRBs live: 7 cached + 0 batch = 7\n");
  assert.equal(old.bindings, 7);
  assert.ok(Number.isNaN(old.rows));
  assert.ok(Number.isNaN(srbCounts(undefined).bindings));
});

test("a growth that replaced buffers without remaking rows, with shared rows and no stale bindings, passes", () => {
  assert.equal(judgeLevelBufferGrow({ replaced: 2, rowsMade: 0, live: { bindings: 9, rows: ROW_CEILING }, stale: 0 }).failed, 0);
});

test("no replacement, rows made again, a row per material, no row count or a stale binding each fail", () => {
  const ok = { replaced: 1, rowsMade: 0, live: { bindings: 9, rows: 1 }, stale: 0 };
  assert.equal(judgeLevelBufferGrow({ ...ok, replaced: 0 }).failed, 1);
  const remade = judgeLevelBufferGrow({ ...ok, rowsMade: 9 });
  assert.equal(remade.failed, 1);
  assert.match(remade.lines[1], /^FAIL 9 material layer rows/);
  const unshared = judgeLevelBufferGrow({ ...ok, live: { bindings: 9, rows: 9 } });
  assert.equal(unshared.failed, 1);
  assert.match(unshared.lines[2], /^FAIL 9 material bindings share 9 layer rows/);
  assert.equal(judgeLevelBufferGrow({ ...ok, live: { bindings: 9, rows: NaN } }).failed, 1);
  assert.equal(judgeLevelBufferGrow({ ...ok, stale: 3 }).failed, 1);
});
