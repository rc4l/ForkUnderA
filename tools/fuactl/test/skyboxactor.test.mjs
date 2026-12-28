// [Doruk-Aksoy] skyboxactor's map, without an engine.
import { test } from "node:test";
import assert from "node:assert/strict";
import { buildSkyboxActorMap, PILLAR, BOXES, VANTAGES } from "../scenarios/skyboxactor.mjs";

test("the skybox room holds a floor-level viewpoint and the pillar before it, joined to nothing the yard reaches", () => {
  const m = buildSkyboxActorMap();
  const viewpoint = m.things.find((t) => t.type === 9080);
  assert.equal(viewpoint.height, 0);
  assert.equal(PILLAR.x - viewpoint.x, 128);
  assert.equal(PILLAR.y, viewpoint.y);
  assert.ok(m.things.some((t) => t.type === PILLAR.type && t.x === PILLAR.x));
  // [Doruk-Aksoy] No line is shared between the yard (x up to 1024) and the skybox room.
  assert.ok(m.vertices.every((v) => v.x <= 1024 || v.x >= 4000));
  assert.equal(BOXES.MAP01.pillar.vantage, VANTAGES[0].name);
});
