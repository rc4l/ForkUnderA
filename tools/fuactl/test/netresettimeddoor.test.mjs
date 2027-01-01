// [MGOOOOOO] netresettimeddoor's reading of the grates and of doors that close behind the server's.
import test from "node:test";
import assert from "node:assert/strict";
import { grateOffsets, closingFaults } from "../scenarios/netresettimeddoor.mjs";

test("the grates' offsets are read in units", () => {
  assert.deepEqual(grateOffsets("midtex floor: line 3 yoff 65536\nother\nmidtex floor: line 4 yoff -32768"), [1, -0.5]);
  assert.deepEqual(grateOffsets(undefined), []);
});

test("a client's door far over the server's half shut one is named, and so is one that never shut", () => {
  const names = ["the server", "a player", "an observer"];
  assert.deepEqual(closingFaults([[64, 64, 64], [20, 24, 60], [0, 0, 8]], names, 32, 24), ["with the server's door at 20 the one on an observer stood at 60"]);
  assert.deepEqual(closingFaults([[64, 64, 64], [20, 24, 26], [0, 0, 0]], names, 32, 24), []);
  assert.deepEqual(closingFaults([[64, 64, 64]], names, 32, 24), ["the server's door stood at 64 and never shut"]);
});
