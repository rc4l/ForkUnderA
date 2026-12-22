// [Doruk-Aksoy] skyboxblends' map and its judge of the skybox pass's translucent draws.
import { test } from "node:test";
import assert from "node:assert/strict";
import { buildSkyboxBlendsWad, blendsSorted, judgeSkyboxBlends } from "../scenarios/skyboxblends.mjs";
import { readWad, parseUdmf } from "../src/udmf.mjs";

test("skyboxblends' map has a skybox viewpoint, half-alpha panes and no sky ceiling", () => {
  const wad = readWad(buildSkyboxBlendsWad());
  const map = parseUdmf(wad.find((l) => l.name === "TEXTMAP").data.toString("latin1"));
  const things = map.things || map.thing, sectors = map.sectors || map.sector, lines = map.linedefs || map.linedef;
  assert.ok(things.some((t) => t.type === 9080));
  assert.equal(lines.filter((l) => l.alpha === 0.5).length, 8);
  assert.ok(sectors.every((s) => s.textureceiling !== "F_SKY1"));
});

test("blendsSorted reads the counter's last frame, or null without it", () => {
  assert.equal(blendsSorted('[{"name":"scene/blends_sorted","unit":"draws","available":true,"last":19479}]'), 19479);
  assert.equal(blendsSorted('[{"name":"scene/blends_sorted","available":false,"last":0}]'), null);
  assert.equal(blendsSorted("Unknown command"), null);
});

test("judgeSkyboxBlends passes an equal count and fails a rise, a missing count or no panes", () => {
  assert.equal(judgeSkyboxBlends("vk", { withPass: 16, withoutPass: 16 }).failed, 0);
  const rose = judgeSkyboxBlends("vk", { withPass: 32, withoutPass: 16 });
  assert.equal(rose.failed, 1);
  assert.match(rose.line, /16 translucent draws/);
  assert.equal(judgeSkyboxBlends("vk", { withPass: null, withoutPass: 16 }).failed, 1);
  assert.equal(judgeSkyboxBlends("vk", { withPass: 0, withoutPass: 0 }).failed, 1);
});
