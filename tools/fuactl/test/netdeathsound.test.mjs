import { test } from "node:test";
import assert from "node:assert/strict";
import { buildWallMap, deathSoundsPlaying, judgeHeard, START, SHOTS } from "../scenarios/netdeathsound.mjs";

test("player 1 faces the west wall from nearer than a rocket's spawn advance", () => {
  const p1 = buildWallMap().things.find((t) => t.type === 1);
  assert.deepEqual([p1.x, p1.y, p1.angle], [START.x, START.y, 180]);
  assert.ok(START.x < 32);
});

test("the death sound is counted under either name, and only where a channel line names it", () => {
  const text = "weapons/rocklx at (1, 2, 3), channel 2\nvile/stop at (1, 2, 3), channel 2\nweapons/rocklf at (1, 2, 3), channel 1\nsay weapons/rocklx at (\n";
  assert.equal(deathSoundsPlaying(text), 2);
  assert.equal(deathSoundsPlaying(""), 0);
});

test("a client faults on two at once or a shot it never heard", () => {
  const members = [{ role: "player" }, { role: "observer" }];
  assert.deepEqual(judgeHeard(members, [1, 1], [SHOTS, SHOTS]), []);
  assert.deepEqual(judgeHeard(members, [2, 1], [SHOTS, SHOTS - 1]),
    ["the player's client played the death sound 2 times at once", `the observer's client heard ${SHOTS - 1} of ${SHOTS} explosions`]);
});
