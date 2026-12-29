// [Doruk-Aksoy] mirrorskybox's maps: which walls are mirrors, and a box for every vantage of every map.
import { test } from "node:test";
import assert from "node:assert/strict";
import { buildMirrorSkyboxMap, CASES, VANTAGES, BOXES, SKY_WALLS, AROUND } from "../scenarios/mirrorskybox.mjs";
import { readWad, parseUdmf, wad, mapLumps } from "../src/udmf.mjs";

const parsed = (c) => parseUdmf(readWad(wad(mapLumps("MAP01", buildMirrorSkyboxMap(c)))).find((l) => l.name === "TEXTMAP").data.toString("latin1"));

test("mirrorskybox's maps have a mirror in the yard, in the skybox, and in both", () => {
  const mirrors = Object.values(CASES).map((c) => {
    const map = parsed(c), lines = map.linedefs || map.linedef, vertices = map.vertices || map.vertex;
    return lines.filter((l) => l.special === 182).map((l) => [vertices[l.v1].x >= 4000 ? "skybox" : "yard", vertices[l.v1].y]);
  });
  assert.deepEqual(mirrors, [[["yard", 1024]], [["skybox", 512]], [["yard", 1024], ["skybox", 0]], [["yard", 1024]], [["yard", 1024]], [], [["yard", 1024]]]);
});

test("mirrorskybox's towers stand apart from the yard and the skybox, taller than both", () => {
  const towers = Object.values(CASES).map((c) => parsed(c)).map((m) => (m.sectors || m.sector).filter((s) => s.heightceiling === 1024).length);
  assert.deepEqual(towers, [0, 0, 0, 1, 1, 1, 1]);
});

test("mirrorskybox's skybox has a wall of its own on every side", () => {
  assert.equal(new Set(Object.values(SKY_WALLS)).size, 4);
});

test("mirrorskybox's crossing wall stands between the mirror and every vantage's reflected eye", () => {
  const at = AROUND.findIndex(([, y]) => y > 1023 && y < 1024), wall = [AROUND[at - 1], AROUND[at]].map(([x, y]) => ({ x, y }));
  const heightAt = (x) => wall[0].y + (x - wall[0].x) * (wall[1].y - wall[0].y) / (wall[1].x - wall[0].x);
  for (const x of [0, 1024]) assert.ok(heightAt(x) > 1024);
  for (const v of VANTAGES) assert.ok(heightAt(v.at.x) < 2048 - v.at.y);
});

test("mirrorskybox judges every vantage of every map", () => {
  for (const map of Object.keys(CASES)) assert.deepEqual(Object.values(BOXES[map]).map((b) => b.vantage), VANTAGES.map((v) => v.name));
});
