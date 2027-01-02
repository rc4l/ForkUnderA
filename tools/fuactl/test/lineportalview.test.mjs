// [Doruk-Aksoy] lineportalview's maps and judges, without an engine.
import { test } from "node:test";
import assert from "node:assert/strict";
import { buildViewWad, crossMap, FAR_X, judgeSpots, judgeWay, LANE_Y, OUT, RISE, sideOf, spotMap, SPOTS, viewsOf, walkScript, WANTED } from "../scenarios/lineportalview.mjs";
import { readWad } from "../src/udmf.mjs";

const EYE = 41;
const near = (viewx) => ({ viewx, viewy: LANE_Y, viewz: EYE, yaw: 0 }), far = (viewy) => ({ viewx: OUT.x, viewy, viewz: EYE + RISE, yaw: 90 });
const through = [...Array.from({ length: WANTED }, (_, i) => near(509 + i * 0.4)), ...Array.from({ length: WANTED }, (_, i) => far(OUT.y + i))];

test("both maps have a portal onto a line of the far room", () => {
  for (const m of [crossMap(), spotMap()]) {
    const [portal, dest] = [m.lines.find((l) => l.id === 1), m.lines.find((l) => l.id === 2)];
    assert.equal(portal.arg0, 2);
    assert.ok(m.vertices[dest.v1].x > FAR_X);
  }
  assert.deepEqual(readWad(buildViewWad()).filter((l) => /^MAP/.test(l.name)).map((l) => l.name), ["MAP01", "MAP02"]);
  assert.ok(walkScript().every(Number.isFinite));
});

test("a view is on one side or the other only with that side's facing and height", () => {
  assert.equal(sideOf(near(400), EYE), "near");
  assert.equal(sideOf(far(200), EYE), "far");
  assert.equal(sideOf({ ...near(256), viewz: EYE + RISE }, EYE), "start");
  assert.equal(sideOf({ ...near(400), yaw: 45 }, EYE), null);
  assert.equal(sideOf({ ...far(200), viewz: EYE }, EYE), null);
  assert.equal(sideOf(near(2000), EYE), null);
});

test("a trace's turns add up to facings, counted from the way in", () => {
  const row = (x, y, deg) => ({ x, y, z: EYE, deg });
  const views = viewsOf([row(4384, 200, 0), row(256, LANE_Y, -90), row(384, LANE_Y, 0), row(4384, 130, 90)]);
  assert.deepEqual(views.map((v) => v.yaw), [90, 0, 0, 90]);
  assert.deepEqual(viewsOf([row(4384, 200, 5)]).map((v) => v.yaw), [5]);
});

test("the way through needs views on both sides of the crossing and none off it", () => {
  assert.deepEqual(judgeWay(through, EYE), []);
  assert.match(judgeWay([...through, near(2000)], EYE).join(), /1 of 13 views off the way, one at \(2000\.0/);
  assert.match(judgeWay([near(400), far(300)], EYE).join(), /skips the crossing/);
});

test("a picture that is missing or differs is named by its spot", () => {
  assert.deepEqual(judgeSpots(SPOTS.map(() => 0)), []);
  assert.match(judgeSpots(SPOTS.map((_, i) => (i ? 0 : null))).join(), /no picture 8 from/);
  assert.match(judgeSpots(SPOTS.map((_, i) => (i === 1 ? 9 : 0))).join(), /8 from the portal facing 30, the picture is 9\.0 off/);
});
