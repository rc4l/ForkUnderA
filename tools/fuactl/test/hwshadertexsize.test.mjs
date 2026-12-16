// [Doruk-Aksoy] The textureSize template: each shader GLDEFS names is in the pk3 and reads its sampler both ways, and our side makes its pipelines at launch.
import test from "node:test";
import assert from "node:assert/strict";
import { readPk3 } from "../src/udmf.mjs";
import { buildTexSizePk3, SIDES, BOXES } from "../scenarios/hwshadertexsize.mjs";

test("each shader GLDEFS names is in the pk3 and calls textureSize and texelFetch on its sampler", () => {
  const files = new Map(readPk3(buildTexSizePk3()).map((f) => [f.name, f.data.toString("utf8")]));
  const gldefs = files.get("gldefs.txt");
  const named = [...gldefs.matchAll(/"(shaders\/\w+\.fp)"/g)].map((m) => m[1]);
  assert.deepEqual(named, ["shaders/size.fp", "shaders/bright.fp"]);
  for (const [shader, sampler] of [["shaders/size.fp", "tex"], ["shaders/bright.fp", "brighttexture"]]) {
    assert.match(files.get(shader), new RegExp(`textureSize\\(${sampler}, 0\\)`), shader);
    assert.match(files.get(shader), new RegExp(`texelFetch\\(${sampler}, `), shader);
  }
});

test("our side makes every pipeline at launch and each wall is judged against UZDoom", () => {
  assert.equal(SIDES.find((s) => s.uzdoom)?.name, "uz");
  assert.equal(SIDES.find((s) => !s.uzdoom).launchCvars.fua_dg_async_pipelines, 0);
  assert.deepEqual(Object.keys(BOXES.MAP01), ["texSize", "brightSize"]);
});
