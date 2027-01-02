import { test } from "node:test";
import assert from "node:assert/strict";
import { buildPolyobjSliverWad, judgePairs, trianglesOf, PAIRS, RAW } from "../scenarios/polyobjsliver.mjs";
import { readWad, parseUdmf } from "../src/udmf.mjs";
import { SPECIAL, ENGINE_THING } from "../src/doomnums.mjs";

test("every pair spawns at one spot, and the tiny sides survive the map text", () => {
  const u = parseUdmf(readWad(buildPolyobjSliverWad()).find((l) => l.name === "TEXTMAP").data.toString("latin1"));
  assert.equal(u.linedef.filter((l) => l.special === SPECIAL.Polyobj_StartLine).length, PAIRS.length * 2);
  const spawns = u.thing.filter((t) => t.type === ENGINE_THING.PolySpawn).map((t) => t.x);
  assert.equal(new Set(spawns).size, PAIRS.length);
  const length = (l) => Math.hypot(u.vertex[l.v1].x - u.vertex[l.v2].x, u.vertex[l.v1].y - u.vertex[l.v2].y);
  assert.equal(u.linedef.filter((l) => length(l) < 0.1).length, PAIRS.length);
});

test("the triangles are counter-clockwise, and each tiny side crosses the slanted wall just past its near end", () => {
  for (const pair of PAIRS) {
    const [one, two] = trianglesOf(pair);
    for (const [a, b, c] of [one, two]) assert.ok((b[0] - a[0]) * (c[1] - a[1]) - (b[1] - a[1]) * (c[0] - a[0]) > 0);
    const past = ([x, y]) => (x * pair.h + y * pair.w - pair.w * pair.h) / Math.hypot(pair.w, pair.h) / RAW;
    assert.ok(past(two[0]) < -6.5536 && past(two[0]) > -10);
    assert.ok(past(two[1]) > 6.5536);
  }
});

test("only every pair drawn, with a BSP built, passes", () => {
  assert.deepEqual(judgePairs(PAIRS.length, 2), []);
  assert.match(judgePairs(0, 0)[0], /at pair 1/);
  assert.match(judgePairs(PAIRS.length, 0)[0], /no pair was built/);
});
