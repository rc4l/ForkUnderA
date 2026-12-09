import { test } from "node:test";
import assert from "node:assert/strict";
import fs from "node:fs";
import { CONFIGS, MAPS, TRACED, snapLevel, drawnRows, drillLag, burrowSends, judgeSends, offPath, judgeTrace, judgeServer, worstOf, LINE_UNITS, FACE_UNITS } from "../scenarios/netburrow.mjs";
import { commandNames, ENUMS } from "../src/netcap.mjs";

test("the configs are legacy, the snapshot at levels 2 and 3, legacy at 100 ms of ping, and the traced maps on the snapshot at 100 ms", () => {
  assert.deepEqual(CONFIGS.map((c) => [c.name, snapLevel(c)]), [["legacy", 0], ["snap", 2], ["snap3", 3], ["ping100", 0], ["snap100", 2]]);
  assert.deepEqual(CONFIGS.find((c) => c.name === "snap100").maps, TRACED);
  assert.deepEqual(TRACED, ["MAP08", "MAP09", "MAP10", "MAP11", "MAP12"]);
});

// [MGOOOOOO] A drill on the server's path is 0 off it wherever between its reads, one held up at a block's top is off by how far it was held, and one before or past its ends by its distance from the nearer end.
test("a drill's distance from the server's path is measured to the nearest part of it", () => {
  const path = [{ x: 300, y: 128, z: 200 }, { x: 452, y: 128, z: 128 }, { x: 460, y: 128, z: 124 }];
  assert.equal(offPath(path, { x: 300, y: 128, z: 200 }), 0);
  assert.ok(offPath(path, { x: 376, y: 128, z: 164 }) < 1e-9);
  assert.ok(Math.abs(offPath(path, { x: 456, y: 128, z: 128 }) - 16 / Math.hypot(8, 4)) < 1e-9);
  assert.equal(offPath(path, { x: 470, y: 128, z: 124 }), 10);
  assert.equal(offPath([{ x: 1, y: 0, z: 0 }, { x: 1, y: 0, z: 0 }], { x: 4, y: 4, z: 0 }), 5);
  assert.equal(offPath([], { x: 4, y: 4, z: 0 }), 0);
});

// [MGOOOOOO] Where the server's drill rests on a plane, a mirror's tic past it is no stray; held up at the block's top far from there it is, and past the bound anywhere.
test("a client's worst reads leave the path's measure out near where the server's drill rests", () => {
  const map = MAPS.MAP11, path = [{ x: 300, y: 128, z: 200 }, { x: 444, y: 128, z: 128 }];
  const w = worstOf([{ x: 440, y: 128, z: 140 }, { x: 600, y: 128, z: 120 }, { x: 452, y: 128, z: 124 }], map, path);
  assert.equal(w.lineAt.x, 600);
  assert.equal(w.face, 7);
  assert.equal(w.faceAt.x, 600);
  assert.equal(worstOf([{ x: 452, y: 128, z: 124 }], map, path).line, 0);
  assert.ok(worstOf([{ x: 452, y: 128, z: 124 }], map, [path[0], { x: 380, y: 128, z: 160 }]).line > 0);
  assert.deepEqual(worstOf([], MAPS.MAP08, path), { line: 0, lineAt: null, face: 0, faceAt: null });
  assert.deepEqual(worstOf([{ x: 1, y: 2, z: 3 }], MAPS.MAP08, []), { line: 0, lineAt: null, face: 0, faceAt: null });
});

test("a trace fails a drill off the path or past the refused face by more than their units", () => {
  const at = { x: 1, y: 2, z: 3 };
  assert.deepEqual(judgeTrace({ line: LINE_UNITS, lineAt: at, face: FACE_UNITS, faceAt: at }), []);
  assert.deepEqual(judgeTrace({ line: 8, lineAt: at, face: 0, faceAt: null }), ["its drill strayed 8.0 off the server's path, at (1.0, 2.0, 3.0)"]);
  assert.deepEqual(judgeTrace({ line: 0, lineAt: null, face: 9.5, faceAt: at }), ["its drill went 9.5 past the face the server's was refused at, at (1.0, 2.0, 3.0)"]);
});

test("a traced map's server drill must rest where its map says", () => {
  assert.deepEqual(judgeServer("MAP08", [{ c: "ZXNetDrillDown", x: 700, y: 128, z: 0, vx: 0, vz: 0 }]), []);
  assert.match(judgeServer("MAP08", [{ c: "ZXNetDrillDown", x: 700, y: 128, z: 0, vx: 8, vz: -4 }])[0], /not at rest on the room's floor/);
  // [MGOOOOOO] Where the tic's whole move across left it, before features/plane-impact, is past where its flight line meets the plane.
  assert.match(judgeServer("MAP08", [{ c: "ZXNetDrillDown", x: 708, y: 128, z: 0, vx: 0, vz: 0 }])[0], /at \(708\.0, 0\.0\)/);
  assert.deepEqual(judgeServer("MAP09", [{ c: "ZXNetDrillUp", x: 684, y: 128, z: 248, vx: 0, vz: 0 }]), []);
  assert.match(judgeServer("MAP09", [{ c: "ZXNetDrillUp", x: 696.9, y: 128, z: 248, vx: 0, vz: 0 }])[0], /at \(696\.9, 248\.0\)/);
  assert.match(judgeServer("MAP12", [{ c: "ZXNetDrillShort", x: 560, y: 128, z: 64, vx: 0, vz: 0 }])[0], /at \(560\.0, 64\.0\)/);
  assert.equal(MAPS.MAP12.bound({ x: 515 }), 10);
  assert.equal(MAPS.MAP11.bound({ z: 120 }), 7);
});

// [Kaori-Chani] A config with no cvars runs the engine's default, the snapshot at level 2.
test("a config with no cvars is the snapshot at level 2", () => {
  assert.equal(snapLevel({ name: "lan" }), 2);
  assert.equal(snapLevel({ serverCvars: { fua_snap: 0, fua_snap_nolegacy: 3 } }), 0);
});

test("a client under the snapshot is read through its mirrors, a legacy row kept only where none shares its id", () => {
  const rows = [{ netid: 5, c: "ZXNetDrill", x: 1 }, { netid: 5, c: "ZXNetDrill", x: 2, mirror: 1 }, { netid: 1, c: "DoomPlayer", x: 3 }];
  assert.deepEqual(drawnRows(rows, true), [rows[1], rows[2]]);
  assert.deepEqual(drawnRows(rows, false), rows);
});

test("the burrow commands in a netcap are counted by their extended id", () => {
  const names = commandNames(fs.readFileSync(ENUMS, "utf8"));
  const ext = Number(Object.entries(names.SVC2).find(([, n]) => n === "SVC2_FUATHINGBURROW")[0]);
  const other = Number(Object.entries(names.SVC2).find(([, n]) => n === "SVC2_FUATHINGSTICK")[0]);
  const text = [`10 1 r 232 ${ext} 40 e8`, `11 2 r 232 ${ext} 40 e8`, `12 1 r 232 ${other} 20 e8`, "not a line"].join("\n");
  assert.equal(burrowSends(text, names), 2);
  assert.equal(burrowSends("", names), 0);
});

test("only a level-3 config judges the server's burrow sends", () => {
  assert.equal(judgeSends("MAP01 snap", 2, 5), null);
  assert.equal(judgeSends("MAP01 snap3", 3, 0), "PASS MAP01 snap3 sends: no burrow command at level 3");
  assert.equal(judgeSends("MAP01 snap3", 3, 2), "FAIL MAP01 snap3 sends: the server sent 2 FuaThingBurrow at level 3");
});

// [Kaori-Chani] Below level 3 a mirror keeps its class's health, and the hidden legacy copy holds the server's.
test("a mirror's row takes its hidden copy's health, and keeps its own where no copy shares its id", () => {
  const rows = [{ netid: 7, c: "ZXNetDummy", x: 600, health: 980 }, { netid: 7, c: "ZXNetDummy", x: 601, health: 1000, mirror: 1 }, { netid: 9, c: "ZXNetDrill", x: 590, health: 1000, mirror: 1 }];
  assert.deepEqual(drawnRows(rows, true), [{ netid: 7, c: "ZXNetDummy", x: 601, health: 980, mirror: 1 }, rows[2]]);
});

test("a client's drill lag is how far east of it the server's is", () => {
  assert.equal(drillLag([{ c: "ZXNetDrill", x: 670 }], [{ c: "ZXNetDrill", x: 568 }]), 102);
  assert.equal(drillLag([{ c: "ZXNetDrill", x: 670 }], []), 0);
});
