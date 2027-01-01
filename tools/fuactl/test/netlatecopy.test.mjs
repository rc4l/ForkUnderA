// [MGOOOOOO] netlatecopy's phantoms: a legacy copy shown after its mirror was gone.
import test from "node:test";
import assert from "node:assert/strict";
import { phantoms } from "../scenarios/netlatecopy.mjs";

const read = (tic, ...actors) => ({ tic, replies: [{ actors: actors.map((a) => ({ c: "ZxBall", x: 928, ...a })) }] });

test("a shot whose mirror went and whose copy shows again is a phantom, by its tics and way", () => {
  const reads = [read(1, { netid: 5, mirror: 1 }, { netid: 5 }), read(2, { netid: 5, x: 900 }), read(3, { netid: 5, x: 860 }), read(4)];
  assert.deepEqual(phantoms(reads, "ZxBall"), { seen: 1, again: 1, tics: 2, far: 68 });
});

test("one drawn to its end, one never mirrored and another class are none", () => {
  const reads = [read(1, { netid: 5, mirror: 1 }, { netid: 6 }, { netid: 7, c: "ZxFlash" }), read(2, { netid: 6 })];
  assert.deepEqual(phantoms(reads, "ZxBall"), { seen: 1, again: 0, tics: 0, far: 0 });
});
