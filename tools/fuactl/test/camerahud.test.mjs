import test from "node:test";
import assert from "node:assert/strict";
import { readWad } from "../src/udmf.mjs";
import { VANTAGES, BOXES, buildCameraHudWad } from "../scenarios/camerahud.mjs";

test("the camera texture is shown by the script alone, on no wall or floor of the map", () => {
  const lumps = readWad(buildCameraHudWad());
  const text = lumps.find((l) => l.name === "TEXTMAP").data.toString("latin1");
  assert.ok(!text.includes("FUACAM"));
  assert.ok(lumps.find((l) => l.name === "ANIMDEFS").data.toString("latin1").includes("FUACAM"));
  assert.ok(lumps.find((l) => l.name === "BEHAVIOR").data.toString("latin1").includes("FUACAM"));
});

test("the picture is judged from the one view", () => assert.ok(BOXES.MAP01[VANTAGES[0].name]));
