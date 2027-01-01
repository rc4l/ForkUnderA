// [MGOOOOOO] netclientspawns' count of the ways a ring went.
import test from "node:test";
import assert from "node:assert/strict";
import { waysOf } from "../scenarios/netclientspawns.mjs";

const ring = (n) => Array.from({ length: n }, (_, i) => ({ x: 100 + 32 * Math.cos((i * Math.PI) / 4), y: 50 + 32 * Math.sin((i * Math.PI) / 4) }));

test("a whole ring goes eight ways, and one whose turns were lost goes one", () => {
  assert.equal(waysOf(ring(8), 100, 50), 8);
  assert.equal(waysOf(ring(3), 100, 50), 3);
  assert.equal(waysOf(Array(8).fill({ x: 132, y: 50 }), 100, 50), 1);
  assert.equal(waysOf([], 100, 50), 0);
});
