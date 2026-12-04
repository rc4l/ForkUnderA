import test from "node:test";
import assert from "node:assert/strict";
import { CAMERA_TID, MAPS, NARROW_RATIO, TARGET, cameraDef, blockWidth, widthFault, buildMap, buildCameraFovPk3 } from "../uzdoom/camerafovparity.mjs";

test("MAP01's camera has CameraFOV 45 and MAP02's the default, each turning the view to itself", () => {
  assert.deepEqual(MAPS, { MAP01: 45, MAP02: null });
  assert.match(cameraDef("MAP01", 45, 20312), /actor ZxFovCamMAP01 20312\n[\s\S]*\tCameraFOV 45\n/);
  assert.doesNotMatch(cameraDef("MAP02", null, 20313), /CameraFOV/);
  assert.match(cameraDef("MAP02", null, 20313), new RegExp(`ChangeCamera\\(${CAMERA_TID}, 1, 0\\)`));
  assert.match(TARGET, /actor ZxFovTarget 20311/);
});

test("a 45-degree camera draws a thing tan 45 over tan 22.5 times as wide as a 90-degree one", () => {
  assert.ok(Math.abs(NARROW_RATIO - 2.4142) < 1e-3);
  assert.equal(widthFault(0.125, 0.053), null);
  assert.match(widthFault(0.053, 0.053), /draws the block 1\.00 times as wide as 90/);
  assert.match(widthFault(0, 0.053), /the block is missing/);
});

test("the block's width is its widest magenta row as a share of the picture", () => {
  const M = [200, 0, 200], G = [128, 128, 128];
  const img = { w: 4, h: 2, channels: 3, colorType: 2, data: Buffer.from([[M, G, G, G], [M, M, M, G]].flat(2)) };
  assert.equal(blockWidth(img), 0.75);
});

test("the camera faces the target across the room, with a player start and both maps packed", () => {
  const things = buildMap(20312).things;
  const cam = things.find((t) => t.type === 20312);
  assert.equal(cam.id, CAMERA_TID);
  assert.equal(cam.angle, 90);
  assert.ok(things.some((t) => t.type === 20311) && things.some((t) => t.type === 1));
  const text = buildCameraFovPk3().toString("latin1");
  for (const name of ["maps/MAP01.wad", "maps/MAP02.wad", "decorate.txt", "sprites/ZXFTA0.png", "textures/ZXGRAY.png"]) assert.ok(text.includes(name), name);
});
