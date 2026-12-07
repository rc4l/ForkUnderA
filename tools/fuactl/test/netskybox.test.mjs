// [Kaori-Chani] The skybox scenario: its tidded viewpoint over a sky room, its configs, and the
// judge of a machine's default skybox and SkyViewpoint rows.
import test from "node:test";
import assert from "node:assert/strict";
import { THING } from "../src/doomnums.mjs";
import { VIEWPOINT, VIEWPOINT_TID, VIEWPOINT_SPOT, CONFIGS, buildSkyboxMap, buildSkyboxPk3,
  viewpointsIn, skyboxFaults } from "../scenarios/netskybox.mjs";

test("one SkyViewpoint, with a tid, apart from a room under a sky ceiling", () => {
  const m = buildSkyboxMap();
  const boxes = m.things.filter((t) => t.type === THING.SkyViewpoint);
  assert.equal(boxes.length, 1);
  assert.deepEqual([boxes[0].x, boxes[0].y, boxes[0].id], [...VIEWPOINT_SPOT, VIEWPOINT_TID]);
  assert.ok(m.sectors.some((s) => s.textureceiling === "F_SKY1"));
  assert.ok(buildSkyboxPk3().toString("latin1").includes("maps/MAP01.wad"));
});

test("the configs are legacy, then levels 2 and 3", () => {
  assert.deepEqual(CONFIGS.map((c) => c.name), ["legacy", "snap", "snap3"]);
  assert.deepEqual(CONFIGS.map((c) => c.serverCvars.fua_snap_nolegacy), [0, 2, 3]);
});

test("skyboxFaults wants no default skybox and one SkyViewpoint row", () => {
  const rows = [{ c: VIEWPOINT }, { c: VIEWPOINT, mirror: 1 }, { c: "DoomPlayer" }];
  assert.equal(viewpointsIn(rows), 2);
  assert.deepEqual(skyboxFaults({ skybox: null, viewpoints: 1 }), []);
  assert.deepEqual(skyboxFaults({ skybox: { class: VIEWPOINT, mirror: 1 }, viewpoints: 2 }), [
    `its default skybox is {"class":"${VIEWPOINT}","mirror":1}, not none`,
    `it lists 2 ${VIEWPOINT} rows, not 1`]);
  assert.deepEqual(skyboxFaults({ skybox: "unread", viewpoints: 1 }),
    ["its default skybox is \"unread\", not none"]);
});
