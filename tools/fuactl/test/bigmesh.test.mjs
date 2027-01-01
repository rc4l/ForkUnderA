import { test } from "node:test";
import assert from "node:assert/strict";
import { buildBigMeshMap, VIEW_X } from "../scenarios/bigmesh.mjs";
import { SPECIAL } from "../src/doomnums.mjs";

const TINY = { cells: 4, size: 64, floors: 3, tag: 1 };

test("every cell of the field holds each 3D floor, and the room watched is the last sector", () => {
  const m = buildBigMeshMap(TINY);
  assert.equal(m.sectors.filter((s) => s.id === TINY.tag).length, TINY.cells ** 2);
  assert.equal(m.lines.filter((l) => l.special === SPECIAL.Sector_Set3DFloor && l.arg0 === TINY.tag).length, TINY.floors);
  assert.equal(m.sectors.length, TINY.cells ** 2 + TINY.floors + 1);
  assert.ok(m.sides.filter((s) => s.sector === m.sectors.length - 1).length === 4 && m.things[0].x > VIEW_X);
});

test("each inner line of the field is two-sided with all three parts textured on both sides", () => {
  const m = buildBigMeshMap(TINY);
  const inner = m.lines.filter((l) => l.twosided);
  assert.equal(inner.length, 2 * TINY.cells * (TINY.cells - 1));
  for (const l of inner) for (const s of [m.sides[l.sidefront], m.sides[l.sideback]]) assert.ok(s.texturetop && s.texturebottom && s.texturemiddle);
});
