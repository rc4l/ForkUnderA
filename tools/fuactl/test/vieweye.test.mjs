import { test } from "node:test";
import assert from "node:assert/strict";
import { aheadError, besideError, fitSine, motionLagMs, orbitError, shake, spread } from "../src/vieweye.mjs";

const near = (got, want, by = 1e-6) => assert.ok(Math.abs(got - want) <= by, `${got} is not ${want}`);

test("a sine's amplitude and phase are found beside a drift", () => {
  const w = 2 * Math.PI / 1.5;
  const f = fitSine(Array.from({ length: 900 }, (_, i) => [i / 200, 5 + 3 * (i / 200) + 7 * Math.cos(w * i / 200 - 0.6)]), 1.5);
  near(f.amp, 7); near(f.phase, 0.6);
  assert.ok(Number.isNaN(fitSine([], 1.5).amp));
});

// [Doruk-Aksoy] A runner whose heading is the aim's as it was `lag` seconds before.
function runner(lag, { period = 1.5, seconds = 6 } = {}) {
  const w = 2 * Math.PI / period, aim = (t) => 40 * Math.cos(w * t), rows = [];
  let x = 0, y = 0;
  for (let i = 0; i < seconds * 200; i++) {
    const t = i / 200, h = aim(t - lag) * Math.PI / 180;
    x += 2 * Math.cos(h); y += 2 * Math.sin(h);
    rows.push({ us: t * 1e6, deg: i ? aim(t) - aim(t - 1 / 200) : 0, x, y, yaw: aim(t) });
  }
  return rows;
}

test("the motion's lag behind the aim is read in milliseconds", () => {
  const a = motionLagMs(runner(0.05), 1.5), b = motionLagMs(runner(0.0786), 1.5);
  near(b.ms - a.ms, 28.6, 0.5);
  near(a.aimed, 40, 0.5);
  assert.ok(a.moved > 30);
});

test("an actor ahead, orbiting or beside another is measured from its place by the eye", () => {
  const rows = Array.from({ length: 400 }, (_, i) => {
    const us = i * 5000, x = i * 2, y = 5, yaw = i * 0.3, a = (8 * us / (1e6 / 35) + 30) * Math.PI / 180, r = yaw * Math.PI / 180;
    return { us, x, y, yaw, a0x: x + 48 * Math.cos(r), a0y: y + 48 * Math.sin(r), a1x: x + 48 * Math.cos(a), a1y: y + 48 * Math.sin(a), a2x: x + 48 * Math.cos(a) + 16, a2y: y + 48 * Math.sin(a) + 3 };
  });
  near(spread(aheadError(rows, 0, 48)).worst, 0);
  near(spread(orbitError(rows, 1, 48, 8)).worst, 0, 1e-3);
  near(spread(besideError(rows, 2, 1, 16, 0)).mean, 3);
  near(spread(shake(rows.map((r) => ({ ...r, a0x: r.x + 9, a0y: r.y })), 0)).worst, 0);
  near(spread(shake(rows.map((r, i) => ({ ...r, a0x: r.x + (i % 2), a0y: r.y })), 0)).worst, 2);
});

test("nothing measured is not a number, and frames of no length are passed over", () => {
  assert.equal(spread([NaN]).n, 0);
  assert.ok(Number.isNaN(spread([]).mean));
  assert.deepEqual(shake([{ us: 1 }, { us: 1 }, { us: 1 }], 0), []);
});
