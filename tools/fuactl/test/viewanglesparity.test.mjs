import test from "node:test";
import assert from "node:assert/strict";
import { CAMERA_TID, MAPS, TARGET, cameraDef, blockMiddle, moveFault, buildMap, buildViewAnglesPk3 } from "../uzdoom/viewanglesparity.mjs";

test("each map's camera turns every player's view to itself, then sets its own view angles", () => {
  assert.deepEqual(Object.keys(MAPS), ["MAP01", "MAP02", "MAP03", "MAP04", "MAP05"]);
  const abs = cameraDef("MAP05", MAPS.MAP05, 20385);
  assert.match(abs, /actor ZxViewCamMAP05 20385\n[\s\S]*\t\+ABSVIEWANGLES\n/);
  assert.match(abs, new RegExp(`ChangeCamera\\(${CAMERA_TID}, 1, 0\\)\\n\\t\\tTNT1 A 0 A_SetViewAngle\\(100\\)`));
  assert.doesNotMatch(cameraDef("MAP01", MAPS.MAP01, 20381), /A_SetView|ABSVIEWANGLES/);
  assert.match(TARGET, /actor ZxViewTarget 20380/);
});

test("a block's move off the unturned map's is judged against UZDoom's", () => {
  const still = { x: 0.63, y: 0.5 }, uzStill = { x: 0.63, y: 0.506 };
  assert.equal(moveFault("MAP01", still, uzStill, still, uzStill), null);
  assert.equal(moveFault("MAP02", { x: 0.715, y: 0.5 }, { x: 0.715, y: 0.507 }, still, uzStill), null);
  assert.match(moveFault("MAP02", { x: 0.7, y: 0.5 }, { x: 0.715, y: 0.507 }, still, uzStill), /MAP02's block moves 0\.070, 0\.000, UZDoom's 0\.085, 0\.001/);
  assert.equal(moveFault("MAP03", still, uzStill, still, uzStill), "MAP03's view never turned");
  assert.match(moveFault("MAP04", null, uzStill, still, uzStill), /MAP04's block is missing/);
});

test("the block's middle is the mean of its magenta pixels as shares of the picture", () => {
  const M = [200, 0, 200], G = [128, 128, 128];
  const img = { w: 4, h: 2, channels: 3, colorType: 2, data: Buffer.from([[G, M, G, G], [G, G, G, M]].flat(2)) };
  assert.deepEqual(blockMiddle(img), { x: 0.5, y: 0.25 });
  assert.equal(blockMiddle({ ...img, data: Buffer.alloc(24, 128) }), null);
});

test("the block stands right of the camera's sight line, with a player start and every map packed", () => {
  const things = buildMap(20381).things;
  const cam = things.find((t) => t.type === 20381), block = things.find((t) => t.type === 20380);
  assert.equal(cam.id, CAMERA_TID);
  assert.ok(block.x > cam.x && things.some((t) => t.type === 1));
  const text = buildViewAnglesPk3().toString("latin1");
  for (const name of [...Object.keys(MAPS).map((m) => `maps/${m}.wad`), "decorate.txt", "sprites/ZXVTA0.png", "textures/ZXGRAY.png"]) assert.ok(text.includes(name), name);
});
