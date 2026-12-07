// [Kaori-Chani] The camera-texture scenario: its textures, barrels and scripts, its configs, and
// the judge of a client's camera textures against the server's.
import test from "node:test";
import assert from "node:assert/strict";
import { PCD } from "../src/acs.mjs";
import { STRINGS, ANIMDEFS, MAP_CAMERA, SPAWNED_CAMERA, SPOT, FOV, THING_SPAWN, BARREL_SPAWN,
  BARREL, MAP_SPOT, SCRIPTS, CONFIGS, buildCameraTexMap, buildCameraTexWad, cameraFaults }
  from "../scenarios/netcameratex.mjs";

test("two camera textures, a map barrel and a spot the second barrel is spawned on", () => {
  assert.equal(ANIMDEFS, "cameratexture ZXCAMA 64 64\ncameratexture ZXCAMB 64 64\n");
  const things = buildCameraTexMap().things;
  assert.ok(things.some((t) => t.type === BARREL && t.id === MAP_CAMERA));
  assert.ok(things.some((t) => t.type === MAP_SPOT && t.id === SPOT));
  assert.ok(!things.some((t) => t.id === SPAWNED_CAMERA));
  const [first, second] = SCRIPTS.map((s) => s.code);
  assert.equal(first.filter((op) => op === PCD.SETCAMERATOTEXTURE).length, 1);
  // [Kaori-Chani] The spawn comes first, then the texture, in one script and so one tic.
  assert.deepEqual(second.slice(0, 10), [PCD.PUSHNUMBER, SPOT, PCD.PUSHNUMBER, BARREL_SPAWN,
    PCD.PUSHNUMBER, 0, PCD.PUSHNUMBER, SPAWNED_CAMERA, PCD.LSPEC1 + 3, THING_SPAWN]);
  assert.deepEqual(second.slice(10, 17), [PCD.PUSHNUMBER, SPAWNED_CAMERA, PCD.PUSHNUMBER,
    STRINGS.indexOf("ZXCAMB"), PCD.PUSHNUMBER, FOV.ZXCAMB, PCD.SETCAMERATOTEXTURE]);
  const text = buildCameraTexWad().toString("latin1");
  assert.ok(text.includes("ANIMDEFS") && text.includes("ZXCAMA"));
});

test("the configs are legacy, level 2 and level 3", () => {
  assert.deepEqual(CONFIGS.map((c) => c.name), ["legacy", "snap", "snap3"]);
  assert.deepEqual(CONFIGS.map((c) => c.serverCvars.fua_snap_nolegacy), [0, 2, 3]);
});

test("cameraFaults wants each texture's camera at the server's net id and field of view", () => {
  const server = [{ texture: "ZXCAMA", fov: 90, netid: 70 },
    { texture: "ZXCAMB", fov: 60, netid: 81 }];
  assert.deepEqual(cameraFaults(server, server.map((r) => ({ ...r, mirror: 1 }))), []);
  assert.deepEqual(cameraFaults(server, [server[0]]), ["ZXCAMB has no camera"]);
  assert.deepEqual(cameraFaults(server, [server[0], { ...server[1], netid: 70 }]),
    ["ZXCAMB's camera is net id 70 at 60, not the server's 81 at 60"]);
  assert.deepEqual(cameraFaults([server[0]], server),
    ["the server lists 1 camera textures, not 2"]);
  assert.deepEqual(cameraFaults(null, server), ["the server lists 0 camera textures, not 2"]);
});
