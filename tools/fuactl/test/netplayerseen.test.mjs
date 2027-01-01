// [MGOOOOOO] Which body of another player a client draws (netplayerseen, netlmsview).
import test from "node:test";
import assert from "node:assert/strict";
import { drawnBody } from "../scenarios/netplayerseen.mjs";
import { shows } from "../scenarios/netlmsview.mjs";

const copy = { player: 1, x: 0, rf: 0 }, mirror = { player: 1, x: 8, mirror: 1, rf: 0 }, other = { player: 2, x: 5, mirror: 1, rf: 0 };

test("the mirror where there is one, else the copy", () => {
  assert.equal(drawnBody([other, copy, mirror], 1), mirror);
  assert.equal(drawnBody([other, copy], 1), copy);
  assert.equal(drawnBody([other], 1), undefined);
});

test("a body shows unless it is missing or hidden", () => {
  assert.equal(shows([copy, mirror], 1), true);
  assert.equal(shows([copy, { ...mirror, rf: 0x8000 }], 1), false);
  assert.equal(shows([other], 1), false);
});
