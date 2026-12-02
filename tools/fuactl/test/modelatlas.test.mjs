import { test } from "node:test";
import assert from "node:assert/strict";
import { buildModelAtlasPk3 } from "../scenarios/modelatlas.mjs";
import { parseAtlasStats, judgeAtlasTaken } from "../scenarios/atlastaken.mjs";

const OK = { what: "model surfaces", drawn: 40, missed: 0, atlasDraws: 12, changed: 0, noise: 0 };

test("a kind all on the atlas with an unchanged frame passes", () => {
  assert.equal(judgeAtlasTaken("x", OK).failed, 0);
});

test("none drawn, nothing from the atlas, some off it, no miss count or a changed frame each fail", () => {
  assert.match(judgeAtlasTaken("x", { ...OK, drawn: 0 }).line, /no model surfaces drew/);
  assert.match(judgeAtlasTaken("x", { ...OK, atlasDraws: 0 }).line, /nothing drew from the atlas/);
  assert.match(judgeAtlasTaken("x", { ...OK, missed: 8 }).line, /8 model surfaces kept bindings of their own/);
  assert.match(judgeAtlasTaken("x", { ...OK, missed: NaN }).line, /no count of model surfaces/);
  assert.match(judgeAtlasTaken("x", { ...OK, changed: 3, noise: 0 }).line, /changed the frame by 3\.0000/);
});

test("the atlas stats are read by name, whatever reasons a build prints", () => {
  const now = parseAtlasStats("sprite atlas on: 12 draws from it, 9 images on 1 pages (missed: 0 refused, 2 model, 5 shape, 0 solid, 0 hud, 0 mirror, 0 fuzz)");
  assert.equal(now.atlasDraws, 12);
  assert.deepEqual(now.misses, { refused: 0, model: 2, shape: 5, solid: 0, hud: 0, mirror: 0, fuzz: 0 });
  const older = parseAtlasStats("sprite atlas on: 3 draws from it, 1 images on 1 pages (missed: 0 refused, 0 model, 4 shape, 2 decal, 0 solid)");
  assert.equal(older.misses.decal, 2);
  const none = parseAtlasStats("");
  assert.ok(Number.isNaN(none.atlasDraws));
  assert.deepEqual(none.misses, {});
});

test("the pk3 holds the map, the actors, their MODELDEF and the prism", () => {
  const text = buildModelAtlasPk3().toString("latin1");
  for (const name of ["maps/MAP01.wad", "decorate.txt", "modeldef.txt", "models/zxprism.obj"]) assert.ok(text.includes(name), name);
});
