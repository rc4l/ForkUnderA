// [Doruk-Aksoy] lineportaldepth's map and boxes, without an engine.
import { test } from "node:test";
import assert from "node:assert/strict";
import { buildLinePortalDepthMap, BOXES, SIDES, CLEARED_AT, HALL, EYE, DEPTH, PORTAL_ID, DEST_ID } from "../scenarios/lineportaldepth.mjs";

test("the hall's north wall leads to its own south wall", () => {
  const m = buildLinePortalDepthMap();
  const portal = m.lines.find((l) => l.id === PORTAL_ID), dest = m.lines.find((l) => l.id === DEST_ID);
  assert.equal(portal.arg0, DEST_ID);
  assert.equal(m.vertices[portal.v1].y, HALL.length);
  assert.equal(m.vertices[dest.v1].y, 0);
  assert.equal(m.sectors.length, 1);
});

test("the cleared box lies inside the third window at 90 degrees across 16:9, clear of the player's own back", () => {
  const { box } = BOXES.MAP01.cleared;
  const across = (x) => 0.5 + x / CLEARED_AT / 2, up = (z) => 0.5 - z / CLEARED_AT / 2 / (9 / 16);
  assert.ok(box[0] > 0.52 && box[2] < across(HALL.width - EYE.x));
  assert.ok(box[1] > up(HALL.height - EYE.height) && box[3] < up(-EYE.height));
  assert.ok(BOXES.MAP01.halls.box[0] > across(HALL.width - EYE.x));
});

test("both engines take the same limit", () => {
  for (const s of SIDES) assert.deepEqual(s.cvars, { r_portal_recursions: DEPTH });
});
