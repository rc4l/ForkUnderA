import { test } from "node:test";
import assert from "node:assert/strict";
import { SKYBOX_ANGLE, SKYBOX_X, CONFIGS, buildMap, buildSkyboxPk3, skyboxRows, judgeRows } from "../scenarios/netskyspin.mjs";

test("the configs are legacy and the snapshot at levels 2 and 3", () => {
  assert.deepEqual(CONFIGS.map((c) => [c.name, c.players, c.observers]), [["legacy", 1, 1], ["snap2", 1, 1], ["snap3", 1, 1]]);
  assert.equal(CONFIGS[0].serverCvars.fua_snap, 0);
  assert.equal(CONFIGS[2].serverCvars.fua_snap_nolegacy, 3);
});

// [Doruk-Aksoy] Past the far cull, where a mirror is not posed each frame.
test("the skybox room lies past the far cull with its viewpoint turned", () => {
  assert.ok(SKYBOX_X > 6000);
  const text = buildMap().textmap();
  assert.match(text, new RegExp(`angle = ${SKYBOX_ANGLE};`));
  assert.ok(buildSkyboxPk3().length > 0);
});

test("only SkyViewpoint rows are taken", () => {
  assert.deepEqual(skyboxRows([{ c: "SkyViewpoint", angle: 270 }, { c: "DoomImp" }]), [{ c: "SkyViewpoint", angle: 270 }]);
  assert.deepEqual(skyboxRows(undefined), []);
});

test("viewpoints that hold their angle across each tic pass", () => {
  assert.deepEqual(judgeRows([[{ c: "SkyViewpoint", angle: SKYBOX_ANGLE }], [{ c: "SkyViewpoint", angle: SKYBOX_ANGLE, mirror: 1 }]]), []);
});

test("a sample with no viewpoint fails, counted", () => {
  assert.deepEqual(judgeRows([[], [{ c: "SkyViewpoint", angle: SKYBOX_ANGLE }]]), ["held no SkyViewpoint in 1 of 2 samples"]);
});

test("a viewpoint facing elsewhere fails", () => {
  assert.deepEqual(judgeRows([[{ c: "SkyViewpoint", angle: 0 }]]), [`faced 0 rather than ${SKYBOX_ANGLE}`]);
});

test("a copy whose tic began at another angle fails, the mirror named", () => {
  assert.match(judgeRows([[{ c: "SkyViewpoint", angle: SKYBOX_ANGLE, pang: 0 }]])[0], /^copy began 1 of 1 rows' tics at 0/);
  assert.match(judgeRows([[{ c: "SkyViewpoint", angle: SKYBOX_ANGLE, pang: 0, mirror: 1 }]])[0], /^mirror began/);
});
