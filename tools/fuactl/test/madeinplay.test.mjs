import { test } from "node:test";
import assert from "node:assert/strict";
import { buildMadeInPlayPk3, judgeMadeInPlay, STEPS, greenPixels, SHADED_BOX, SHADED_PIXELS } from "../scenarios/madeinplay.mjs";

test("the made-in-play map builds and every step names its action", () => {
  assert.ok(buildMadeInPlayPk3().length > 0);
  assert.ok(STEPS.every((s) => s.action && s.commands.length > 0));
});

test("steps that make no shader or pipeline pass", () => {
  assert.equal(judgeMadeInPlay("x", [{ action: "floor marks", shaders: 0, pipelines: 0 }]).failed, 0);
});

test("a step that compiles in play fails, named with what it made", () => {
  const r = judgeMadeInPlay("x", [{ action: "floor marks", shaders: 2, pipelines: 2 }, { action: "menu", shaders: 0, pipelines: 0 }, { action: "automap", shaders: 0, pipelines: 2 }]);
  assert.equal(r.failed, 1);
  assert.equal(r.line, "FAIL x: made in play by floor marks (2 shaders, 2 pipelines), automap (0 shaders, 2 pipelines)");
});

// [Doruk-Aksoy] The post-process step must draw, or a shader left out would pass it by making nothing.
test("a step that never drew fails, and one that drew passes", () => {
  const idle = judgeMadeInPlay("x", [{ action: "post", shaders: 0, pipelines: 0, ran: 0 }, { action: "menu", shaders: 0, pipelines: 0 }]);
  assert.equal(idle.failed, 1);
  assert.equal(idle.line, "FAIL x: post never drew");
  assert.equal(judgeMadeInPlay("x", [{ action: "post", shaders: 0, pipelines: 0, ran: NaN }]).failed, 1);
  assert.equal(judgeMadeInPlay("x", [{ action: "post", shaders: 0, pipelines: 0, ran: 3 }]).failed, 0);
});

test("the post-process map declares a shader of each stage", () => {
  const text = buildMadeInPlayPk3().toString("latin1");
  for (const stage of ["beforebloom", "scene", "screen"]) assert.match(text, new RegExp(`HardwareShader PostProcess ${stage}`));
  assert.ok(STEPS.some((s) => s.ran === "gpu/post/passes"));
});

test("a binary without the counters fails rather than passing on nothing", () => {
  assert.match(judgeMadeInPlay("x", []).line, /no gpu\/made/);
  assert.match(judgeMadeInPlay("x", [{ action: "menu", shaders: NaN, pipelines: 0 }]).line, /no gpu\/made/);
});

// [Doruk-Aksoy] The shaded steps spawn what the map's GLDEFS shades and judge it by the shader's green.
test("the shaded steps name shaded actors and a weapon the pk3 declares", () => {
  const text = buildMadeInPlayPk3().toString("latin1");
  for (const t of ["Sprite \"MEDIA0\"", "Texture \"BROWN1\"", "Sprite \"SHTGA0\"", "ZXHUDG"]) assert.ok(text.includes(`HardwareShader ${t}`), t);
  assert.ok(text.includes("graphics/ZXHUDG.png"));
  const shaded = STEPS.filter((s) => s.shaded);
  assert.equal(shaded.length, 4);
  for (const s of shaded) for (const cmd of s.commands.filter((x) => x.startsWith("summon "))) assert.ok(text.includes(`Actor ${cmd.slice(7)}\n`), cmd);
});

test("green pixels are counted inside the box only", () => {
  const frame = (w, h, paint) => { const data = Buffer.alloc(w * h * 3); for (let y = 0; y < h; y++) for (let x = 0; x < w; x++) data.set(paint(x, y), (y * w + x) * 3); return { w, h, channels: 3, data }; };
  assert.equal(greenPixels(frame(10, 10, () => [0, 200, 0]), [0, 0, 1, 1]), 100);
  assert.equal(greenPixels(frame(10, 10, () => [0, 200, 0]), [0, 0, 0.5, 0.5]), 25);
  assert.equal(greenPixels(frame(10, 10, () => [120, 150, 100]), [0, 0, 1, 1]), 0);
  assert.ok(SHADED_PIXELS > 0 && SHADED_BOX[3] < 1);
});
