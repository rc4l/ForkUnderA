import { test } from "node:test";
import assert from "node:assert/strict";
import { anyMoved, CONFIGS, FEWEST_ROUNDS, inRoom, MAX_APART, MOST_PLAIN, walkVerdict } from "../scenarios/netsmartchase.mjs";
import { LANES } from "../scenarios/smartchase.mjs";

test("a walker missing on a client fails, one within the limit passes, one further off fails, and so does a client compared too seldom", () => {
  const quiet = Array.from({ length: FEWEST_ROUNDS }, () => []);
  const near = { what: "ZxWalk20 7 3.0 units apart", apart: 3 };
  assert.equal(walkVerdict("c", [...quiet, [near]]).failed, 0);
  assert.equal(walkVerdict("c", [...quiet, [near], [{ ...near, apart: MAX_APART + 1 }]]).failed, 1);
  assert.equal(walkVerdict("c", [...quiet, [{ what: "ZxWalk20 7 is missing" }]]).failed, 1);
  assert.equal(walkVerdict("c", [...quiet, [{ what: "DoomPlayer 1 is missing" }, { what: "ZxWalk20 7 facing 90 off" }]]).failed, 0);
  assert.equal(walkVerdict("c", quiet.slice(1)).failed, 1);
});

test("walkers count as arrived in the room alone, and every config runs at snapshot level 3", () => {
  assert.equal(inRoom([{ c: "ZxWalk20", x: 500 }, { c: "ZxWalk20", x: 1500 }, { c: "DoomPlayer", x: 256 }]), 1);
  assert.ok(MOST_PLAIN < LANES.reduce((n, l) => n + 4 * l.kinds.length, 0));
  for (const c of CONFIGS) assert.equal(c.serverCvars.fua_snap_nolegacy, 3);
});

test("a walker counts as awake once it has left its spot", () => {
  const at = (x) => [{ netid: 7, c: "ZxWalk20", x, y: 0 }];
  assert.equal(anyMoved(at(100), at(104)), false);
  assert.equal(anyMoved(at(100), at(140)), true);
  assert.equal(anyMoved([], at(140)), false);
});
