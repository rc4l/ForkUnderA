import { test } from "node:test";
import assert from "node:assert/strict";
import { judgeModelAtlas, buildModelAtlasPk3 } from "../scenarios/modelatlas.mjs";

const OK = { surfaces: 40, modelMisses: 0, atlasDraws: 12, changed: 0, noise: 0 };

test("model surfaces all on the atlas with an unchanged frame pass", () => {
  assert.equal(judgeModelAtlas("x", OK).failed, 0);
});

test("no model drawn, nothing from the atlas, a model off it, no miss count or a changed frame each fail", () => {
  assert.match(judgeModelAtlas("x", { ...OK, surfaces: 0 }).line, /no model surface drew/);
  assert.match(judgeModelAtlas("x", { ...OK, atlasDraws: 0 }).line, /nothing drew from the atlas/);
  assert.match(judgeModelAtlas("x", { ...OK, modelMisses: 8 }).line, /8 model surfaces kept bindings of their own/);
  assert.equal(judgeModelAtlas("x", { ...OK, modelMisses: NaN }).failed, 1);
  assert.match(judgeModelAtlas("x", { ...OK, changed: 3, noise: 0 }).line, /changed the frame by 3\.0000/);
});

test("the pk3 holds the map, the actors, their MODELDEF and the prism", () => {
  const text = buildModelAtlasPk3().toString("latin1");
  for (const name of ["maps/MAP01.wad", "decorate.txt", "modeldef.txt", "models/zxprism.obj"]) assert.ok(text.includes(name), name);
});
