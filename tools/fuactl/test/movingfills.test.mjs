import test from "node:test";
import assert from "node:assert/strict";
import { PLATFORM_TAG, GRID, TOP, TRAVEL, PAUSES, buildMovingFillsWad, judgeMovingFills } from "../scenarios/movingfills.mjs";
import { PICTURE_TOLERANCE } from "../scenarios/manymovers.mjs";

test("the map holds GRID x GRID tagged platforms that cross the room's floor, their walls untextured", () => {
  const text = buildMovingFillsWad().toString("latin1");
  assert.equal([...text.matchAll(new RegExp(`id = ${PLATFORM_TAG};`, "g"))].length, GRID * GRID);
  assert.ok(TOP > 0 && TOP - TRAVEL < 0);
  assert.equal([...text.matchAll(/texturebottom = /g)].length, 4);
});

test("frames are held below the floor, above it and below it again", () => {
  assert.deepEqual(PAUSES.map((p) => p.holds({ floor: -20 })), [true, false, true]);
  assert.deepEqual(PAUSES.map((p) => p.holds({ floor: 20 })), [false, true, false]);
  assert.ok(PAUSES.every((p) => !p.holds({ floor: 0 }) && !p.holds(null)));
});

test("the verdict wants fills that changed, but not on every frame, and every paused frame as rebuilt", () => {
  const ok = { kept: 0.9, changed: 0.2, pauses: [{ name: "below", state: { floor: -20 }, held: true, diff: 0.1 }] };
  const first = (p) => ({ ...ok, pauses: [{ ...ok.pauses[0], ...p }] });
  assert.equal(judgeMovingFills("x", ok).failed, 0);
  assert.match(judgeMovingFills("x", ok).line, /0\.20 subsectors a frame refilled, the frames paused below \(floor -20, 0\.1\) as rebuilt/);
  assert.match(judgeMovingFills("x", { ...ok, kept: 0 }).line, /worked out again on every frame/);
  assert.match(judgeMovingFills("x", { ...ok, changed: 0 }).line, /no subsector's fill changed/);
  assert.match(judgeMovingFills("x", first({ held: false, state: null })).line, /no frame paused below \(floor undefined\)/);
  assert.match(judgeMovingFills("x", first({ diff: null })).line, /no capture/);
  assert.match(judgeMovingFills("x", first({ diff: PICTURE_TOLERANCE + 1 })).line, /differs from the rebuilt one by 4\.0/);
});
