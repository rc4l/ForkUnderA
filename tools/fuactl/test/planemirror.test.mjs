import { test } from "node:test";
import assert from "node:assert/strict";
import { buildPlaneMirrorWad, BOXES, FLOOR_REFLECT } from "../scenarios/planemirror.mjs";
import { readWad, parseUdmf } from "../src/udmf.mjs";

// [Doruk-Aksoy] MAP01 reflects through Sector_SetPlaneReflection in its BEHAVIOR, MAP02 through the floor_reflect key alone.
test("MAP01 sets the mirror by script and MAP02 by the floor_reflect key", () => {
  const lumps = readWad(buildPlaneMirrorWad()).map((l) => l.name);
  assert.deepEqual(lumps, ["MAP01", "TEXTMAP", "BEHAVIOR", "ENDMAP", "MAP02", "TEXTMAP", "ENDMAP"]);
  const maps = readWad(buildPlaneMirrorWad()).filter((l) => l.name === "TEXTMAP").map((l) => parseUdmf(l.data.toString("latin1")));
  assert.equal(maps[0].sector[0].floor_reflect, undefined);
  assert.ok(Math.abs(maps[1].sector[0].floor_reflect - FLOOR_REFLECT) < 1e-9);
  assert.deepEqual(BOXES.MAP01, BOXES.MAP02);
});
