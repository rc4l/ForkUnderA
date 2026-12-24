// [Doruk-Aksoy] voxelframe's map and its judge of the prop's class.
import { test } from "node:test";
import assert from "node:assert/strict";
import { buildVoxelFrameWad, judgeVoxelFrame, PROP } from "../scenarios/voxelframe.mjs";
import { readWad, parseUdmf } from "../src/udmf.mjs";

test("voxelframe's wad holds the prop's class, a frame-A voxel between the markers, and the prop on the map", () => {
  const wad = readWad(buildVoxelFrameWad());
  const names = wad.map((l) => l.name);
  const vx = names.indexOf("VX_START");
  assert.ok(vx >= 0);
  assert.equal(names[vx + 1], `${PROP.sprite}A`);
  assert.equal(names[vx + 2], "VX_END");
  assert.match(wad.find((l) => l.name === "DECORATE").data.toString("latin1"), new RegExp(`actor ${PROP.name} ${PROP.ednum}`));
  const map = parseUdmf(wad.find((l) => l.name === "TEXTMAP").data.toString("latin1"));
  assert.ok((map.things || map.thing).some((t) => t.type === PROP.ednum));
});

test("judgeVoxelFrame passes one prop and fails an Unknown, a missing prop or no list", () => {
  assert.equal(judgeVoxelFrame("vk", ["DoomPlayer", PROP.name]).failed, 0);
  assert.equal(judgeVoxelFrame("vk", ["DoomPlayer", "Unknown"]).failed, 1);
  assert.equal(judgeVoxelFrame("vk", ["DoomPlayer"]).failed, 1);
  assert.equal(judgeVoxelFrame("vk", null).failed, 1);
});
