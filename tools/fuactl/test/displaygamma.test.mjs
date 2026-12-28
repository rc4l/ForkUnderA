// [Doruk-Aksoy] displaygamma's map and its judges, on synthetic pictures.
import { test } from "node:test";
import assert from "node:assert/strict";
import { buildDisplayGammaWad, rampLevel, shownBounds, judgeShown, judgeFrameKept, levelsIn, SETTINGS, ROOMS } from "../scenarios/displaygamma.mjs";
import { readWad, parseUdmf } from "../src/udmf.mjs";

// [Doruk-Aksoy] A picture holding every level once a row, each passed through `f`.
const picture = (f = (l) => l, { w = 256, h = 4, channels = 3 } = {}) => {
  const data = new Uint8Array(w * h * channels);
  for (let i = 0; i < w * h; i++) for (let ch = 0; ch < 3; ch++) data[i * channels + ch] = Math.round(f(i % w % 256));
  return { w, h, channels, data };
};

test("the map has a dark, a middle and a bright room, one for each place the picture is taken", () => {
  const parsed = parseUdmf(readWad(buildDisplayGammaWad()).find((l) => l.name === "TEXTMAP").data.toString("latin1"));
  const sectors = parsed.sectors || parsed.sector;
  assert.deepEqual(sectors.map((s) => Number(s.lightlevel)), [64, 144, 255]);
  assert.equal(ROOMS.length, sectors.length);
});

test("the settings start and end at the default and bend the curve every way between", () => {
  const plain = (s) => s.gamma === 1 && s.contrast === 1 && s.brightness === 0;
  assert.ok(plain(SETTINGS[0]) && plain(SETTINGS.at(-1)));
  assert.ok(SETTINGS.some((s) => s.gamma > 1) && SETTINGS.some((s) => s.gamma < 1) && SETTINGS.some((s) => s.contrast !== 1) && SETTINGS.some((s) => s.brightness !== 0));
});

test("the default ramp is the level itself, and the ends of the others are held to 0..255", () => {
  for (const l of [0, 1, 100, 255]) assert.equal(rampLevel(SETTINGS[0], l), l);
  assert.equal(rampLevel({ gamma: 1, contrast: 3, brightness: 0 }, 0), 0);
  assert.equal(rampLevel({ gamma: 2, contrast: 3, brightness: 0 }, 10), 0);
  assert.equal(rampLevel({ gamma: 1, contrast: 3, brightness: 0.8 }, 255), 255);
  assert.ok(Math.abs(rampLevel({ gamma: 2, contrast: 1, brightness: 0 }, 64) - 127.75) < 0.1);
});

test("every level's bounds hold the ramp's own level", () => {
  for (const s of SETTINGS) shownBounds(s).forEach(([lo, hi], l) => assert.ok(lo <= rampLevel(s, l) && rampLevel(s, l) <= hi));
});

test("a picture on the curve passes at every setting, whatever its channels", () => {
  for (const s of SETTINGS) assert.equal(judgeShown(s.name, s, picture(), picture((l) => rampLevel(s, l), { channels: 4 })), null);
});

test("a frame shown as drawn fails at every setting but the default, as an engine that set the monitor's ramp shows it", () => {
  for (const s of SETTINGS) {
    const fault = judgeShown(s.name, s, picture(), picture());
    if (s.name.startsWith("default")) assert.equal(fault, null);
    else assert.match(fault, /off the curve/);
  }
});

test("a missing picture or one of another size fails", () => {
  assert.match(judgeShown("a", SETTINGS[0], null, picture()), /the frame could not be captured/);
  assert.match(judgeShown("a", SETTINGS[0], picture(), null), /the shown picture could not be captured/);
  assert.match(judgeShown("a", SETTINGS[0], picture(), picture(undefined, { h: 5 })), /256x5 and the frame 256x4/);
});

test("the frame a screenshot reads may not follow the setting", () => {
  assert.equal(judgeFrameKept("a", picture(), picture((l) => Math.min(l + 1, 255))), null);
  assert.match(judgeFrameKept("a", picture(), picture((l) => rampLevel(SETTINGS[1], l))), /changed by up to 6\d levels/);
  assert.match(judgeFrameKept("a", null, picture()), /could not be captured/);
  assert.match(judgeFrameKept("a", picture(), picture(undefined, { h: 5 })), /changed size/);
});

test("a picture's levels are counted", () => {
  assert.equal(levelsIn(picture()), 256);
  assert.equal(levelsIn(picture(() => 7)), 1);
});
