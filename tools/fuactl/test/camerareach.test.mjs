// [Doruk-Aksoy] camerareach's map and its judge of the unreached platform's rebakes.
import { test } from "node:test";
import assert from "node:assert/strict";
import { buildCameraReachWad, movedPlaneCount, judgeCameraReach } from "../scenarios/camerareach.mjs";
import { readWad, parseUdmf } from "../src/udmf.mjs";

test("camerareach's map has a camera spot, a tagged platform sector apart from the player's room, and the camera texture", () => {
  const wad = readWad(buildCameraReachWad());
  const map = parseUdmf(wad.find((l) => l.name === "TEXTMAP").data.toString("latin1"));
  const things = map.things || map.thing, sectors = map.sectors || map.sector;
  assert.ok(things.some((t) => t.type === 9001 && t.id === 5));
  assert.ok(sectors.some((s) => s.id === 2 && s.heightfloor === 0));
  assert.ok(sectors.some((s) => s.heightfloor === -64));
  assert.match(wad.find((l) => l.name === "ANIMDEFS").data.toString("latin1"), /cameratexture REACHCAM/);
  assert.ok(wad.some((l) => l.name === "BEHAVIOR"));
});

test("movedPlaneCount reads fua_bake_dirty's moved-plane count, or null without it", () => {
  assert.equal(movedPlaneCount("sector invalidations since load: 3 light-only, 41 moved a plane, 0 re-baked in the last frame\n"), 41);
  assert.equal(movedPlaneCount("Unknown command"), null);
  assert.equal(movedPlaneCount(undefined), null);
});

test("judgeCameraReach passes an unchanged count and fails a rise or a missing count", () => {
  assert.equal(judgeCameraReach("vk", { before: 4, after: 4, seconds: 3 }).failed, 0);
  const rose = judgeCameraReach("vk", { before: 4, after: 90, seconds: 3 });
  assert.equal(rose.failed, 1);
  assert.match(rose.line, /86 rebakes/);
  assert.equal(judgeCameraReach("vk", { before: null, after: 2, seconds: 3 }).failed, 1);
});
