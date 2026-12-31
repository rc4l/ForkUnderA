// [Doruk-Aksoy] lineportalviews' maps: where each window and mirror is, and that every map is judged, without an engine.
import { test } from "node:test";
import assert from "node:assert/strict";
import { buildLinePortalViewsMap, CASES, VANTAGES, BOXES, FAR_WALLS, DEST_ID, SIZE, FAR_X, SKY_X, UPPER_X } from "../scenarios/lineportalviews.mjs";
import { SPECIAL, THING } from "../src/doomnums.mjs";

const roomAt = (x) => ({ [FAR_X]: "far", [UPPER_X]: "upper", [SKY_X]: "skybox" }[Math.floor(x / 4000) * 4000] ?? "yard");
const placed = (m, special) => m.lines.filter((l) => l.special === special).map((l) => {
  const a = m.vertices[l.v1], b = m.vertices[l.v2], along = roomAt(Math.min(a.x, b.x));
  return `${along} ${a.y === b.y ? (a.y === SIZE ? "north" : "south") : (a.x % 4000 === 0 ? "west" : "east")}`;
});

test("lineportalviews' windows and mirrors stand where each map says", () => {
  const maps = Object.values(CASES).map(buildLinePortalViewsMap);
  assert.deepEqual(maps.map((m) => placed(m, SPECIAL.Line_SetPortal)), [["yard north"], ["yard north"], ["yard north"], ["skybox north"], ["yard north"], ["yard south"]]);
  assert.deepEqual(maps.map((m) => placed(m, SPECIAL.Line_Mirror)), [[], [], [], [], ["far east"], ["yard north"]]);
  for (const m of maps) assert.equal(m.lines.filter((l) => l.id === DEST_ID).length, 1);
});

test("lineportalviews has a skybox viewpoint only where a sky is seen", () => {
  assert.deepEqual(Object.values(CASES).map((c) => buildLinePortalViewsMap(c).things.filter((t) => t.type === THING.SkyViewpoint).length), [1, 0, 0, 1, 0, 0]);
});

test("lineportalviews' far rooms have a wall of their own on every side", () => {
  assert.equal(new Set(Object.values(FAR_WALLS)).size, 4);
});

test("lineportalviews judges every map from vantages it has", () => {
  assert.deepEqual(Object.keys(BOXES), Object.keys(CASES));
  for (const boxes of Object.values(BOXES)) for (const { vantage } of Object.values(boxes)) assert.ok(VANTAGES.some((v) => v.name === vantage));
});
