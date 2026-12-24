import test from "node:test";
import assert from "node:assert/strict";
import { PICKED_TID, VANTAGES, buildSkyboxHorizonMap, buildSkyboxHorizonWad } from "../scenarios/skyboxhorizon.mjs";
import { SPECIAL, THING } from "../src/doomnums.mjs";

test("the court's sky shows only through horizon lines and picks the second skybox", () => {
  const m = buildSkyboxHorizonMap();
  const court = m.sectors.findIndex((s) => s.textureceiling === "F_SKY1");
  assert.equal(m.sectors.filter((s) => s.textureceiling === "F_SKY1").length, 1);
  const courtWalls = m.lines.filter((l) => l.sideback === undefined && m.sides[l.sidefront].sector === court);
  assert.equal(courtWalls.length, 3);
  assert.ok(courtWalls.every((l) => l.special === SPECIAL.Line_Horizon));
  const views = m.things.filter((t) => t.type === THING.SkyViewpoint);
  assert.deepEqual(views.map((t) => t.id), [undefined, PICKED_TID]);
  assert.deepEqual(m.things.filter((t) => t.type === THING.SkyPicker).map((t) => t.arg0), [PICKED_TID]);
});

test("the eye stands under the room's own ceiling, looking north into the court", () => {
  const [{ at }] = VANTAGES;
  assert.ok(at.y < 512 && at.angle === 90 && at.pitch < 0);
  assert.ok(buildSkyboxHorizonWad().toString("latin1").includes("MAP01"));
});
