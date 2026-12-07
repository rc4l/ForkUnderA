import { test } from "node:test";
import assert from "node:assert/strict";
import fs from "node:fs";
import { CONFIGS, snapLevel, drawnRows, drillLag, burrowSends, judgeSends } from "../scenarios/netburrow.mjs";
import { commandNames, ENUMS } from "../src/netcap.mjs";

test("the configs are legacy, the snapshot at levels 2 and 3, and legacy at 100 ms of ping", () => {
  assert.deepEqual(CONFIGS.map((c) => [c.name, snapLevel(c)]), [["legacy", 0], ["snap", 2], ["snap3", 3], ["ping100", 0]]);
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
