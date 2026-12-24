import test from "node:test";
import assert from "node:assert/strict";
import { SLOPE_TAG, GRID, SLOPE_CENTRE, SLOPE_RISE, PAUSES, SLAB_ALPHA, CROSS_TAG, MOVER_TAG, STILL_SLAB, MOVER_SLAB, MOVER_RISE, ABOVE_STILL, CROSS_PAUSES, slopedFloor, buildSlopesWad, buildCrossingSlabsWad, buildManyMoversSlopesPk3 } from "../scenarios/manymoversslopes.mjs";
import { buildManyMovers3dWad } from "../scenarios/manymovers3d.mjs";

test("a sloped floor's plane passes through its centre height and rises by its slope", () => {
  const p = slopedFloor(512, SLOPE_CENTRE, SLOPE_RISE);
  const [a, c, d] = [p.floorplane_a, p.floorplane_c, p.floorplane_d].map((f) => Number(f.text));
  const z = (x) => -(a * x + d) / c;
  assert.ok(Math.abs(z(512) - SLOPE_CENTRE) < 1e-9);
  assert.ok(Math.abs(z(576) - (SLOPE_CENTRE + 64 * SLOPE_RISE)) < 1e-9);
  assert.ok(Math.abs(a * a + c * c - 1) < 1e-12);
  assert.equal(p.floorplane_b.text, "0.0");
});

test("the slopes map holds GRID x GRID tagged sloped platforms set sliding by one script", () => {
  const text = buildSlopesWad().toString("latin1");
  assert.equal([...text.matchAll(new RegExp(`id = ${SLOPE_TAG};`, "g"))].length, GRID * GRID);
  assert.equal([...text.matchAll(/floorplane_a = /g)].length, GRID * GRID);
  assert.ok(text.includes("REDWALL"));
});

test("the pk3 carries the slopes, the translucent slabs and the crossing slabs as three maps", () => {
  const text = buildManyMoversSlopesPk3().toString("latin1");
  assert.ok(["MAP01", "MAP02", "MAP03"].every((m) => text.includes(`maps/${m}.wad`)));
  assert.ok(buildManyMovers3dWad({ name: "MAP02", alpha: SLAB_ALPHA }).toString("latin1").includes(`arg3 = ${SLAB_ALPHA};`));
  assert.ok(buildManyMovers3dWad().toString("latin1").includes("arg3 = 255;"));
});

test("the slopes are held with the first platform's centre mid-travel", () => {
  assert.equal(PAUSES.length, 1);
  assert.ok(PAUSES[0].holds({ floor: 30 }));
  assert.ok(!PAUSES[0].holds({ floor: SLOPE_CENTRE }));
  assert.ok(!PAUSES[0].holds({ floor: 0 }));
  assert.ok(!PAUSES[0].holds(null));
});

test("the crossing map holds GRID x GRID pits under a still and a moving translucent slab, the mover rising from wholly below the still one to wholly above it", () => {
  const text = buildCrossingSlabsWad().toString("latin1");
  assert.equal([...text.matchAll(new RegExp(`id = ${CROSS_TAG};`, "g"))].length, GRID * GRID);
  assert.equal([...text.matchAll(new RegExp(`id = ${MOVER_TAG};`, "g"))].length, 1);
  assert.equal([...text.matchAll(new RegExp(`arg0 = ${CROSS_TAG};`, "g"))].length, 2);
  assert.equal([...text.matchAll(new RegExp(`arg3 = ${SLAB_ALPHA};`, "g"))].length, 2);
  assert.ok(MOVER_SLAB[1] < STILL_SLAB[0] && MOVER_SLAB[0] + MOVER_RISE > STILL_SLAB[1]);
  assert.ok(ABOVE_STILL[0] > STILL_SLAB[1] && ABOVE_STILL[1] <= MOVER_SLAB[0] + MOVER_RISE);
});

test("the crossing slabs are held with the mover above the still slab", () => {
  assert.ok(CROSS_PAUSES[0].holds({ floor: 75 }));
  assert.ok(!CROSS_PAUSES[0].holds({ floor: MOVER_SLAB[0] }));
  assert.ok(!CROSS_PAUSES[0].holds({ floor: 50 }));
  assert.ok(!CROSS_PAUSES[0].holds(null));
});
