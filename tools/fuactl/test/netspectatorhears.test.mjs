import { test } from "node:test";
import assert from "node:assert/strict";
import { eyesIn } from "../scenarios/netspectatorhears.mjs";

// [MGOOOOOO] Each player's own line is read, and none is no eyes.
test("netspectatorhears reads whose eyes a server goes by", () => {
  const text = "eyes of 1: own at 128 256\neyes of 11: told at -3400 256\neyes of 2: watched at 3400 256\n";
  assert.deepEqual(eyesIn(text, 1), { whose: "own", x: 128 });
  assert.deepEqual(eyesIn(text, 11), { whose: "told", x: -3400 });
  assert.deepEqual(eyesIn(text, 2), { whose: "watched", x: 3400 });
  assert.equal(eyesIn(text, 3), null);
});
