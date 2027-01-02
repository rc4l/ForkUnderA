// [Doruk-Aksoy] textureswaps' judge, and the counters it reads.
import test from "node:test";
import assert from "node:assert/strict";
import { buildTextureSwapsWad, judgeSwaps, parseAppends } from "../scenarios/textureswaps.mjs";

const at = (appends, rebuilds = 2) => ({ appends, rebuilds });
const good = { before: at(8), after: at(8), stale: 0.1, shown: 40 };

test("surfaces that swap where they lie pass", () => {
  assert.equal(judgeSwaps("x", good).failed, 0);
});

test("copies left behind, a rebuild, an old picture, twin textures and missing counters each fail", () => {
  assert.match(judgeSwaps("x", { ...good, after: at(640) }).line, /^FAIL x: 632 copies put on the end/);
  assert.match(judgeSwaps("x", { ...good, after: at(8, 3) }).line, /1 whole-level rebuild/);
  assert.match(judgeSwaps("x", { ...good, stale: 12 }).line, /12\.0 off the level made again/);
  assert.match(judgeSwaps("x", { ...good, stale: NaN }).line, /^FAIL/);
  assert.match(judgeSwaps("x", { ...good, shown: 0 }).line, /look alike/);
  assert.match(judgeSwaps("x", { ...good, after: null }).line, /no fua_dg_dynstats counters/);
});

test("the counters are read from the command's line, and the map builds", () => {
  const line = "| 12 geometry patches (3 verts moved), 7240 appends (0 new, 0 resized, 7240 rebatched, 0 revived) (4248 verts, 0% of slack) | geometry: 3 scene rebuilds since load, last";
  assert.deepEqual(parseAppends(line), { appends: 7240, rebuilds: 3 });
  assert.equal(parseAppends("nothing"), null);
  assert.ok(buildTextureSwapsWad().length > 0);
});
