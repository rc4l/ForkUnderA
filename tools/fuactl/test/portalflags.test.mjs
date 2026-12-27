// [Doruk-Aksoy] portalflags' maps carry the UDMF keys on the planes they test, without an engine.
import { test } from "node:test";
import assert from "node:assert/strict";
import { buildDisabledStackMap, buildNoRenderSkyMap, BOXES, VANTAGES, SKYBOX_TID } from "../scenarios/portalflags.mjs";

test("MAP01's stacked ceiling is disabled and MAP02's skybox ceiling is norender", () => {
  const stack = buildDisabledStackMap();
  assert.equal(stack.sectors.filter((s) => s.portal_ceil_disabled).length, 1);
  assert.equal(stack.sectors.find((s) => s.portal_ceil_disabled).textureceiling, "CEIL3_5");
  const sky = buildNoRenderSkyMap();
  assert.equal(sky.sectors.find((s) => s.portal_ceil_norender).textureceiling, "F_SKY1");
  assert.ok(sky.things.some((t) => t.id === SKYBOX_TID));
});

test("each map's box looks from a vantage the scenario has", () => {
  const names = VANTAGES.map((v) => v.name);
  for (const map of Object.values(BOXES)) for (const b of Object.values(map)) assert.ok(names.includes(b.vantage));
});
