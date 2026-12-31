// [Doruk-Aksoy] lineportalwalls' maps, without an engine.
import { test } from "node:test";
import assert from "node:assert/strict";
import { buildWallMap, buildTwoSidedMap, buildSideBySideMap, buildLinePortalWallsWad, BOXES, VANTAGES, SHORT, WEDGE, MOVER,
  PORTAL_ID, PORTAL_ID2, DEST_ID, DEST_ID2 } from "../scenarios/lineportalwalls.mjs";
import { readWad } from "../src/udmf.mjs";

const lineOf = (m, id) => m.lines.find((l) => l.id === id);
const at = (m, v) => m.vertices[v];

test("a short far room stands inside the yard's height, and its wall carries an upper and a lower", () => {
  const m = buildWallMap({ far: SHORT });
  const [yard, far] = m.sectors;
  assert.ok(far.heightfloor > yard.heightfloor && far.heightceiling < yard.heightceiling);
  const side = m.sides[lineOf(m, PORTAL_ID).sidefront];
  assert.ok(side.texturetop && side.texturebottom);
  assert.equal(lineOf(m, PORTAL_ID).sideback, undefined);
  assert.equal(lineOf(m, PORTAL_ID).arg0, DEST_ID);
});

test("the two-sided window faces the player and its destination faces away from the moved eye", () => {
  const m = buildTwoSidedMap(true);
  const portal = lineOf(m, PORTAL_ID), dest = lineOf(m, DEST_ID);
  for (const l of [portal, dest]) assert.ok(l.sideback !== undefined && l.twosided);
  // [Doruk-Aksoy] A line's front is on its right: east-going faces south, west-going north.
  assert.ok(at(m, portal.v2).x > at(m, portal.v1).x);
  assert.ok(at(m, dest.v2).x < at(m, dest.v1).x);
  assert.equal(m.sides[portal.sidefront].texturemiddle, "MIDGRATE");
  assert.equal(m.sides[dest.sideback].texturemiddle, "MIDGRATE");
  const plain = buildTwoSidedMap();
  assert.equal(plain.sides[lineOf(plain, PORTAL_ID).sidefront].texturemiddle, undefined);
  // [Doruk-Aksoy] The wedge meets the destination's west end and lies wholly on its near side.
  assert.ok(WEDGE.some(([x, y]) => x === at(m, dest.v2).x && y === at(m, dest.v2).y));
  assert.ok(WEDGE.every(([, y]) => y <= at(m, dest.v1).y));
});

test("the two windows and their destinations each meet end to end, in the same order", () => {
  const m = buildSideBySideMap();
  const [a, b, da, db] = [PORTAL_ID, PORTAL_ID2, DEST_ID, DEST_ID2].map((id) => lineOf(m, id));
  assert.equal(a.v2, b.v1);
  assert.equal(da.v1, db.v2);
  assert.deepEqual([a.arg0, b.arg0], [DEST_ID, DEST_ID2]);
});

test("every map is in the wad and judged from a vantage it has, and the moved ones name their mover", () => {
  const names = readWad(buildLinePortalWallsWad()).map((l) => l.name);
  for (const [map, boxes] of Object.entries(BOXES)) {
    assert.ok(names.includes(map));
    for (const { box, vantage } of Object.values(boxes)) {
      assert.ok(VANTAGES.some((v) => v.name === vantage));
      assert.ok(box[0] < box[2] && box[1] < box[3]);
    }
  }
  assert.equal(buildWallMap({ far: { id: MOVER } }).sectors[1].id, MOVER);
  assert.equal(buildWallMap({ yard: { id: MOVER } }).sectors[0].id, MOVER);
});
