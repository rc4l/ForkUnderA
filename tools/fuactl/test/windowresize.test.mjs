// [Doruk-Aksoy] windowresize's map and its judge, on synthetic pictures.
import { test } from "node:test";
import assert from "node:assert/strict";
import { buildWindowResizeWad, judgeStep, windowShowsPresent, STEPS } from "../scenarios/windowresize.mjs";
import { readWad, parseUdmf } from "../src/udmf.mjs";

// [Doruk-Aksoy] A w by h picture whose pixels are a pattern, shifted right by `shift` columns over black, as a swapchain left at another size shows it.
const picture = (w, h, { channels = 4, shift = 0 } = {}) => {
  const data = new Uint8Array(w * h * channels);
  for (let y = 0; y < h; y++) for (let x = 0; x < w; x++) {
    const v = x < shift ? 0 : ((x - shift) * 7 + y * 13) % 256;
    for (let ch = 0; ch < 3; ch++) data[(y * w + x) * channels + ch] = v;
  }
  return { w, h, channels, data };
};
const ok = { ok: true, width: 64, height: 48 };

test("the map is one fully lit room with a start in it", () => {
  const lumps = readWad(buildWindowResizeWad());
  const parsed = parseUdmf(lumps.find((l) => l.name === "TEXTMAP").data.toString("latin1"));
  const sectors = parsed.sectors || parsed.sector, things = parsed.things || parsed.thing;
  assert.equal(sectors.length, 1);
  assert.equal(Number(sectors[0].lightlevel), 255);
  assert.equal(things.filter((t) => Number(t.type) === 1).length, 1);
});

test("a step passes when the window shows the engine's frame at the asked size, whatever their channels", () => {
  assert.equal(judgeStep(STEPS[0], ok, picture(64, 48), picture(64, 48, { channels: 3 })), null);
  assert.equal(judgeStep({ name: "grown", setsize: [64, 48] }, ok, picture(64, 48), picture(64, 48)), null);
});

test("a picture left at another size, cut off or over black, fails", () => {
  assert.match(judgeStep(STEPS[0], ok, picture(64, 48, { shift: 16 }), picture(64, 48)), /another picture than the engine's frame/);
});

// [Doruk-Aksoy] A hidden desktop's compositor keeps OpenGL's window at its GDI paint, and the engine's shot has the window's size even when its present does not, so nothing there can judge it.
test("a hidden OpenGL window cannot show its present, every other can", () => {
  assert.equal(windowShowsPresent("opengl", true), false);
  assert.equal(windowShowsPresent("opengl", false), true);
  assert.equal(windowShowsPresent("vulkan", true), true);
});

test("a wrong client size, sizes apart or a missing capture fails", () => {
  assert.match(judgeStep({ name: "grown", setsize: [80, 48] }, ok, picture(64, 48), picture(64, 48)), /64x48, not the 80x48/);
  assert.match(judgeStep(STEPS[0], ok, picture(64, 48), picture(32, 48)), /window is 64x48 and the engine drew 32x48/);
  assert.match(judgeStep(STEPS[0], { ok: false }, picture(64, 48), picture(64, 48)), /window could not be captured/);
  assert.match(judgeStep(STEPS[0], null, null, picture(64, 48)), /window could not be captured/);
  assert.match(judgeStep(STEPS[0], ok, picture(64, 48), null), /engine's frame could not be captured/);
});
