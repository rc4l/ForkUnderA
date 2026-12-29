// [Doruk-Aksoy] mirrorskybox's maps: which walls are mirrors, and a box for every vantage of every map.
import { test } from "node:test";
import assert from "node:assert/strict";
import { buildMirrorSkyboxMap, CASES, VANTAGES, BOXES, SKY_WALLS } from "../scenarios/mirrorskybox.mjs";
import { readWad, parseUdmf, wad, mapLumps } from "../src/udmf.mjs";

const parsed = (c) => parseUdmf(readWad(wad(mapLumps("MAP01", buildMirrorSkyboxMap(c)))).find((l) => l.name === "TEXTMAP").data.toString("latin1"));

test("mirrorskybox's maps have a mirror in the yard, in the skybox, and in both", () => {
  const mirrors = Object.values(CASES).map((c) => {
    const map = parsed(c), lines = map.linedefs || map.linedef, vertices = map.vertices || map.vertex;
    return lines.filter((l) => l.special === 182).map((l) => [vertices[l.v1].x >= 4000 ? "skybox" : "yard", vertices[l.v1].y]);
  });
  assert.deepEqual(mirrors, [[["yard", 1024]], [["skybox", 512]], [["yard", 1024], ["skybox", 0]]]);
});

test("mirrorskybox's skybox has a wall of its own on every side", () => {
  assert.equal(new Set(Object.values(SKY_WALLS)).size, 4);
});

test("mirrorskybox judges every vantage of every map", () => {
  for (const map of Object.keys(CASES)) assert.deepEqual(Object.values(BOXES[map]).map((b) => b.vantage), VANTAGES.map((v) => v.name));
});
