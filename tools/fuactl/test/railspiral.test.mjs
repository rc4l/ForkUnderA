import { test } from "node:test";
import assert from "node:assert/strict";
import { TURRETS, LATER, DECORATE, buildRailSpiralPk3, spiralOf, judgeSpirals } from "../scenarios/railspiral.mjs";

// [Doruk-Aksoy] A turret's spiral particle as world.particles lists it, `k` tics after it fired.
const spiral = (t, k) => ({ color: 0, ttl: (t.duration || 35) - k, alpha: 1 - k * t.fadestep, fadestep: t.fadestep, size: 3, sizestep: 0, bright: 0, x: 0, y: 0, z: 0 });
const [dflt, ten] = TURRETS;

test("each turret fires one spiral-only rail with its duration when activated, and the pk3 holds the map and DECORATE", () => {
  assert.match(DECORATE, /ZxSpiralDefault : SwitchableDecoration 20530[\s\S]*Active:[\s\S]*A_CustomRailgun\(0, 0, "FF 00 00", "none", 5, 0, 0, "BulletPuff", 0, 0, 0, 0\)/);
  assert.match(DECORATE, /A_CustomRailgun\(0, 0, "00 00 FF", "none", 5, 0, 0, "BulletPuff", 0, 0, 0, 10\)/);
  const text = buildRailSpiralPk3().toString("latin1");
  assert.ok(text.includes("maps/MAP01.wad") && text.includes("decorate.txt"));
});

test("a spiral is picked out by its size and fade step, not a trail's or another turret's", () => {
  const rows = [spiral(dflt, 2), spiral(ten, 2), { ...spiral(dflt, 2), size: 2 }, { ...spiral(ten, 2), sizestep: -0.1 }];
  assert.equal(spiralOf(rows, dflt).length, 1);
  assert.equal(spiralOf(rows, ten).length, 1);
  assert.deepEqual(spiralOf(null, dflt), []);
});

test("the default spiral must outlast LATER tics where the 10-tic one must not, both shown at the first read", () => {
  const early = [spiral(dflt, 1), spiral(ten, 1)];
  assert.deepEqual(judgeSpirals(early, [spiral(dflt, 1 + LATER)]), []);
  // [Doruk-Aksoy] The fault fixed: a ttl of 0 ended the default spiral at its first tic.
  assert.deepEqual(judgeSpirals([spiral(ten, 1)], []), [
    "ZxSpiralDefault's spiral (duration 0) is gone by its first read",
    `ZxSpiralDefault's spiral (duration 0) is gone ${LATER} tics after it fired`,
  ]);
  assert.match(judgeSpirals(early, [spiral(dflt, 21), spiral(ten, 21), spiral(ten, 21)]).join(), /2 of ZxSpiralTen's spiral particles \(duration 10\) are still there/);
  assert.match(judgeSpirals(undefined, undefined).join(), /ZxSpiralTen's spiral \(duration 10\) is gone by its first read/);
});
