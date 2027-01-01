// [MGOOOOOO] cameraslab's judge: both screens go dark with the room they show.
import test from "node:test";
import assert from "node:assert/strict";
import { readWad } from "../src/udmf.mjs";
import { buildCameraSlabWad, SCREENS, DARKENS, judgeCameraSlab } from "../scenarios/cameraslab.mjs";

const moved = (by) => Object.fromEntries(Object.keys(SCREENS).map((name, i) => [name, by[i]]));

test("both screens going dark pass, and one that keeps its picture or gave none fails by name", () => {
  assert.equal(judgeCameraSlab("x", moved([DARKENS, 60])).failed, 0);
  const kept = judgeCameraSlab("x", moved([45, 0]));
  assert.equal(kept.failed, 1);
  assert.match(kept.line, /^FAIL x: the 3D floor's screen kept its old picture \(0\.0, needs 20\)$/);
  assert.match(judgeCameraSlab("x", moved([null, 45])).line, /the wall's screen kept its old picture \(no capture/);
});

test("one screen is a wall's own and the other a 3D floor's side", () => {
  const map = readWad(buildCameraSlabWad()).map((l) => l.data?.toString("latin1") || "").join("\n");
  assert.ok(map.includes('texturebottom = "WALLCAM"') && map.includes('texturemiddle = "SLABCAM"'));
});
