import test from "node:test";
import assert from "node:assert/strict";
import { PLATFORM_TAG, GRID, REBUILT_CEILING, WALL_REBUILT_SHARE, PICTURE_TOLERANCE, CEILING, CEILING_TRAVEL, PAUSES, buildManyMoversWad, judgeManyMovers, meanOf, midTravel } from "../scenarios/manymovers.mjs";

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

test("the verdict wants floors and walls lifted, next to none baked again and every paused frame as re-baked, lifted and settled", () => {
  const frame = (name) => ({ name, state: { floor: 32, ceiling: 112 }, held: true, diff: 0.5, settledDiff: 0.2 });
  const ok = { lifted: 64, rebuilt: 0, wallsLifted: 256, wallsRebuilt: 2, pauses: [frame("home"), frame("mid-travel")] };
  const second = (p) => ({ ...ok, pauses: [ok.pauses[0], { ...ok.pauses[1], ...p }] });
  assert.equal(judgeManyMovers("x", ok).failed, 0);
  assert.match(judgeManyMovers("x", ok).line, /paused home \(floor 32, ceiling 112\) as re-baked lifted \(0\.5\) and settled \(0\.2\), mid-travel/);
  assert.match(judgeManyMovers("x", { ...ok, lifted: 0 }).line, /0 floors a frame lifted/);
  assert.match(judgeManyMovers("x", { ...ok, rebuilt: REBUILT_CEILING + 1 }).line, /floors a frame baked again while 64\.0 were lifted/);
  assert.equal(judgeManyMovers("x", { ...ok, rebuilt: 0.2, rebuiltCeiling: 0.25 }).failed, 0);
  assert.match(judgeManyMovers("x", { ...ok, rebuilt: 0.3, rebuiltCeiling: 0.25 }).line, /0\.30 floors a frame baked again/);
  assert.match(judgeManyMovers("x", { ...ok, wallsLifted: 0 }).line, /0 walls a frame lifted/);
  assert.match(judgeManyMovers("x", { ...ok, wallsRebuilt: WALL_REBUILT_SHARE * 256 + 1 }).line, /walls a frame baked again while 256\.0 were lifted/);
  // [Doruk-Aksoy] With walls left out, as along slopes, walls baked again or never lifted pass.
  assert.equal(judgeManyMovers("x", { ...ok, wallsLifted: 0, wallsRebuilt: 500, walls: false }).failed, 0);
  assert.match(judgeManyMovers("x", second({ held: false, state: null })).line, /no frame paused mid-travel \(floor undefined, ceiling undefined\)/);
  assert.match(judgeManyMovers("x", second({ diff: null })).line, /no capture of the frame paused mid-travel/);
  assert.match(judgeManyMovers("x", second({ settledDiff: null })).line, /no capture/);
  assert.match(judgeManyMovers("x", second({ diff: PICTURE_TOLERANCE + 1 })).line, /lifted frame paused mid-travel \(floor 32, ceiling 112\) differs from the re-baked one/);
  assert.match(judgeManyMovers("x", second({ settledDiff: PICTURE_TOLERANCE + 1 })).line, /settled frame paused mid-travel .* differs from the re-baked one/);
});

test("the ceilings are first held home, then the floors mid-travel under moving ceilings", () => {
  const [home, mid] = PAUSES;
  assert.ok(home.holds({ floor: 64, ceiling: CEILING }));
  assert.ok(!home.holds({ floor: 64, ceiling: CEILING - 1 }));
  assert.ok(!home.holds(null));
  assert.ok(mid.holds({ floor: 32, ceiling: CEILING - 8 }));
  assert.ok(!mid.holds({ floor: 32, ceiling: CEILING }));
  assert.ok(!mid.holds({ floor: 32, ceiling: CEILING - CEILING_TRAVEL }));
  assert.ok(!mid.holds({ floor: 64, ceiling: CEILING - 8 }));
  assert.ok(!mid.holds(null));
});

test("mid-travel is well away from the baked height and the room's floor", () => {
  assert.ok(midTravel(32));
  assert.ok(!midTravel(64));
  assert.ok(!midTravel(0));
  assert.ok(!midTravel(null));
});
