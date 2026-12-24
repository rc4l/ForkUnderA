import { test } from "node:test";
import assert from "node:assert/strict";
import { STANDS, POSED, POSE, BOXES, SIDES, buildFramePoseWad } from "../scenarios/framepose.mjs";

test("the pose moves the column across the room in the same sector, mirrored about the view's centre", () => {
  assert.equal(STANDS.y, POSED.y);
  assert.equal(STANDS.x + POSED.x, 512, "mirrored about the player's x of 256");
  assert.equal(POSE, `TallRedColumn ${POSED.x} ${POSED.y}`);
});

test("both column boxes must change between the sides and the wall between them must not", () => {
  const { left, right, between } = BOXES.MAP01;
  for (const b of [left, right]) assert.ok(b.floor > 0 && b.ceiling === undefined);
  assert.ok(between.ceiling !== undefined && between.floor === undefined);
  assert.ok(left.box[2] < between.box[0] && between.box[2] < right.box[0], "the boxes do not overlap");
  assert.ok(Math.abs(left.box[0] + right.box[2] - 1) < 1e-9 && Math.abs(left.box[2] + right.box[0] - 1) < 1e-9, "mirrored about the centre");
  for (const b of [left, right, between]) assert.deepEqual(b.pair, ["still", "posed"]);
});

test("only the posed side sets the dev pose, and the wad holds the map", () => {
  assert.deepEqual(SIDES.map((s) => s.launchCvars?.fua_dev_pose), [undefined, POSE]);
  assert.ok(buildFramePoseWad().toString("latin1").includes("MAP01"));
});
