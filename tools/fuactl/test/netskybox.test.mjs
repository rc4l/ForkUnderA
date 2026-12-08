// [Kaori-Chani] The skybox scenario: its two maps' viewpoints and light, its configs, and the judge
// of a machine's default skybox and rows against the server's.
import test from "node:test";
import assert from "node:assert/strict";
import { THING } from "../src/doomnums.mjs";
import { VIEWPOINT, LIGHT, NEAR_SPOT, FAR_SPOT, LIGHT_SPOT, MAPS, CONFIGS, buildSkyboxMap,
  buildSkyboxPk3, rowsAt, skyboxKey, skyboxFaults, serverFaults }
  from "../scenarios/netskybox.mjs";

const things = (name, type) => buildSkyboxMap(name).things.filter((t) => t.type === type);

test("MAP01's viewpoints all carry a tid, one past the cull, beside a light under a sky", () => {
  const boxes = things("MAP01", THING.SkyViewpoint);
  assert.deepEqual(boxes.map((b) => [b.x, b.y, b.id]), [[...NEAR_SPOT, 5], [...FAR_SPOT, 6]]);
  assert.ok(FAR_SPOT[0] - 128 > 4096, "the far one lies past fua_snap_cull_dist");
  assert.deepEqual(things("MAP01", THING.PointLight).map((l) => [l.x, l.y]), [LIGHT_SPOT]);
  assert.equal(buildSkyboxMap("MAP01").sectors[0].textureceiling, "F_SKY1");
});

test("MAP02's far viewpoint has no tid, so it is the server's default, and it has no light", () => {
  const boxes = things("MAP02", THING.SkyViewpoint);
  assert.deepEqual(boxes.map((b) => [b.x, b.y, b.id]),
    [[...NEAR_SPOT, 7], [...FAR_SPOT, undefined]]);
  assert.equal(things("MAP02", THING.PointLight).length, 0);
  const text = buildSkyboxPk3().toString("latin1");
  assert.ok(text.includes("maps/MAP01.wad") && text.includes("maps/MAP02.wad"));
});

test("the configs are legacy, then level 3", () => {
  assert.deepEqual(CONFIGS.map((c) => c.name), ["legacy", "snap3"]);
  assert.deepEqual(CONFIGS.map((c) => c.serverCvars.fua_snap_nolegacy), [0, 3]);
});

test("rows count by class at a spot, and a default compares by class and tid alone", () => {
  const rows = [{ c: VIEWPOINT, x: 1408, y: 128 }, { c: VIEWPOINT, x: 1408, y: 128, mirror: 1 },
    { c: VIEWPOINT, x: 6128, y: 128 }, { c: LIGHT, x: 256, y: 256 }];
  assert.equal(rowsAt(rows, VIEWPOINT, NEAR_SPOT), 2);
  assert.equal(rowsAt(rows, LIGHT, LIGHT_SPOT), 1);
  assert.equal(skyboxKey({ class: VIEWPOINT, tid: 0, mirror: 1 }),
    skyboxKey({ class: VIEWPOINT, tid: 0 }));
  assert.equal(skyboxKey(null), "null");
  assert.equal(skyboxKey(undefined), "\"unread\"");
});

test("skyboxFaults holds a machine to the server's default and one row each", () => {
  const one = [{ c: VIEWPOINT, x: 1408, y: 128 }, { c: VIEWPOINT, x: 6128, y: 128 },
    { c: LIGHT, x: 256, y: 256 }];
  assert.deepEqual(skyboxFaults("MAP01", { skybox: null, serverSkybox: null, rows: one }), []);
  const mirrored = [...one, { c: LIGHT, x: 256, y: 256, mirror: 1 }];
  assert.deepEqual(skyboxFaults("MAP01", { skybox: { class: VIEWPOINT, tid: 5, mirror: 1 },
    serverSkybox: null, rows: mirrored }), [
    `its default skybox is {"class":"${VIEWPOINT}","tid":5}, not null`,
    `it lists 2 ${LIGHT} rows, not 1`]);
  assert.deepEqual(skyboxFaults("MAP02", { skybox: { class: VIEWPOINT, tid: 0, mirror: 1 },
    serverSkybox: { class: VIEWPOINT, tid: 0 }, rows: [{ c: VIEWPOINT, x: 1408, y: 128 }] }),
  [`it lists 0 ${VIEWPOINT} rows for tid 0, not 1`]);
});

test("serverFaults wants MAP01 without a default and MAP02's untidded viewpoint as it", () => {
  assert.deepEqual(serverFaults("MAP01", null), []);
  assert.equal(serverFaults("MAP01", { class: VIEWPOINT, tid: 5 }).length, 1);
  assert.deepEqual(serverFaults("MAP02", { class: VIEWPOINT, tid: 0 }), []);
  assert.equal(serverFaults("MAP02", null).length, 1);
  assert.deepEqual(Object.keys(MAPS), ["MAP01", "MAP02"]);
});
