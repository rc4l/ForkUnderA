// [Doruk-Aksoy] stacknest's map, without an engine.
import { test } from "node:test";
import assert from "node:assert/strict";
import { buildStackNestMap, ROOMS, TIDS, DX, VANTAGES, BOXES } from "../scenarios/stacknest.mjs";
import { THING } from "../src/doomnums.mjs";

const inRoom = (x, room) => x > room * DX && x < room * DX + 512;

test("each stack's lower anchor stands in a room and its upper one in the room above", () => {
  const m = buildStackNestMap();
  TIDS.forEach((tid, i) => {
    const lower = m.things.find((t) => t.id === tid && t.type === THING.LowerStackLookOnly);
    const upper = m.things.find((t) => t.id === tid && t.type === THING.UpperStackLookOnly);
    assert.ok(inRoom(lower.x, i) && inRoom(upper.x, i + 1), `stack ${tid}`);
  });
});

test("each room's floor meets the ceiling of the room below, and only the top room is open to the sky", () => {
  for (let i = 1; i < ROOMS.length; i++) assert.equal(ROOMS[i].heightfloor, ROOMS[i - 1].heightceiling);
  assert.deepEqual(ROOMS.map((r) => r.textureceiling === "F_SKY1"), [false, false, true]);
});

// [Doruk-Aksoy] Brick under a brown sky averaged out to the sky's colour, so a build that showed sky through the middle room passed.
test("the top room's walls are a colour the sky can't pass for", () => {
  assert.equal(ROOMS[2].wall, "COMPBLUE");
  assert.equal(new Set(ROOMS.map((r) => r.wall)).size, ROOMS.length);
});

test("every vantage looks up from the bottom room at the boxes' part of the frame", () => {
  for (const v of VANTAGES) { assert.ok(v.at.pitch < 0); assert.ok(inRoom(v.at.x, 0)); }
  for (const { box } of Object.values(BOXES.MAP01)) assert.ok(box[3] <= 0.5);
});
