// [Doruk-Aksoy] linkedview's map, without an engine.
import { test } from "node:test";
import assert from "node:assert/strict";
import { buildLinkedViewMap, buildLinkedViewWad, BOXES, DX, HANGING, PLANE_Z, SIDE_Y, VANTAGES } from "../scenarios/linkedview.mjs";
import { planeSteps } from "../scenarios/linkedplay.mjs";
import { SPECIAL, THING } from "../src/doomnums.mjs";
import { readWad } from "../src/udmf.mjs";

const bright = buildLinkedViewMap({ lightlevel: 192 }), dark = buildLinkedViewMap({ lightlevel: 96, dark: true });

test("the window's two lines face each other and every room is closed", () => {
  const [a, b] = bright.lines.filter((l) => l.special === 156);
  assert.deepEqual([a.id, a.arg0, b.id, b.arg0], [1, 2, 2, 1]);
  const at = (l) => [bright.vertices[l.v1], bright.vertices[l.v2]];
  assert.equal(at(a)[0].y + SIDE_Y, at(b)[1].y);
  assert.equal(at(a)[1].y + SIDE_Y, at(b)[0].y);
  // [Doruk-Aksoy] Walked with the sector on its right, each room's outline comes back to where it began.
  for (const sector of bright.sectors.keys()) {
    const edges = bright.lines.flatMap((l) => [[l.sidefront, l.v1, l.v2], [l.sideback, l.v2, l.v1]]).filter(([side]) => bright.sides[side]?.sector === sector);
    assert.deepEqual(edges.map(([, from]) => from).sort(), edges.map(([, , to]) => to).sort());
    assert.ok(edges.length >= 4);
  }
});

test("the upper room stands on the lower one, both planes linked by their own anchor and reference", () => {
  const [lower, upper] = [11, 12].map((tag) => bright.sectors.find((s) => s.id === tag));
  assert.equal(lower.heightceiling, upper.heightfloor);
  assert.deepEqual(planeSteps({ linedef: bright.lines, vertex: bright.vertices }), [[DX, 0], [-DX, 0]]);
});

test("a pillar hangs through the plane and another stands in the window; the dark map has a light by each", () => {
  const hanging = bright.things.find((t) => t.type === HANGING);
  assert.ok(hanging.height < PLANE_Z && hanging.height + 128 > PLANE_Z);
  assert.ok(bright.things.some((t) => t.type === THING.TechPillar));
  assert.equal(dark.things.filter((t) => t.type === THING.PointLight && t.x > DX).length, 2);
  assert.ok(readWad(buildLinkedViewWad()).some((l) => l.name === "DECORATE"));
  const mirrors = buildLinkedViewMap({ lightlevel: 192, mirror: true }).lines.filter((l) => l.special === SPECIAL.Line_Mirror);
  assert.ok(mirrors.length === 1 && !bright.lines.some((l) => l.special === SPECIAL.Line_Mirror));
  assert.ok(VANTAGES.length === 4 && Object.keys(BOXES).length === 3);
});
