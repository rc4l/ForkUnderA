import test from "node:test";
import assert from "node:assert/strict";
import { PLATFORM_TAG, GRID, REBUILT_CEILING, WALL_REBUILT_SHARE, PICTURE_TOLERANCE, buildManyMoversWad, judgeManyMovers, meanOf, midTravel } from "../scenarios/manymovers.mjs";

test("the map holds GRID x GRID tagged platforms with their faces red, half of them pegged", () => {
  const text = buildManyMoversWad().toString("latin1");
  assert.equal([...text.matchAll(new RegExp(`id = ${PLATFORM_TAG};`, "g"))].length, GRID * GRID);
  assert.equal([...text.matchAll(/dontpegbottom = true;/g)].length, GRID * GRID / 2 * 4);
  assert.ok(text.includes("FLAT14"));
  assert.ok(text.includes("REDWALL"));
});

test("a counter's mean, 0 for one never counted", () => {
  const rows = [{ name: "mesh/flats_lifted", mean: "12.5" }];
  assert.equal(meanOf(rows, "mesh/flats_lifted"), 12.5);
  assert.equal(meanOf(rows, "mesh/flats_rebuilt"), 0);
});

test("the verdict wants floors and walls lifted, next to none baked again and the paused frame as re-baked, lifted and settled", () => {
  const ok = { lifted: 64, rebuilt: 0, wallsLifted: 256, wallsRebuilt: 2, floor: 32, diff: 0.5, settledDiff: 0.2 };
  assert.equal(judgeManyMovers("x", ok).failed, 0);
  assert.match(judgeManyMovers("x", { ...ok, lifted: 0 }).line, /0 floors a frame lifted/);
  assert.match(judgeManyMovers("x", { ...ok, rebuilt: REBUILT_CEILING + 1 }).line, /floors a frame baked again while 64\.0 were lifted/);
  assert.match(judgeManyMovers("x", { ...ok, wallsLifted: 0 }).line, /0 walls a frame lifted/);
  assert.match(judgeManyMovers("x", { ...ok, wallsRebuilt: WALL_REBUILT_SHARE * 256 + 1 }).line, /walls a frame baked again while 256\.0 were lifted/);
  assert.match(judgeManyMovers("x", { ...ok, floor: 64 }).line, /mid-travel \(floor 64\)/);
  assert.match(judgeManyMovers("x", { ...ok, diff: null }).line, /no capture/);
  assert.match(judgeManyMovers("x", { ...ok, settledDiff: null }).line, /no capture/);
  assert.match(judgeManyMovers("x", { ...ok, diff: PICTURE_TOLERANCE + 1 }).line, /lifted frame differs from the re-baked one/);
  assert.match(judgeManyMovers("x", { ...ok, settledDiff: PICTURE_TOLERANCE + 1 }).line, /settled frame differs from the re-baked one/);
});

test("mid-travel is well away from the baked height and the room's floor", () => {
  assert.ok(midTravel(32));
  assert.ok(!midTravel(64));
  assert.ok(!midTravel(0));
  assert.ok(!midTravel(null));
});
