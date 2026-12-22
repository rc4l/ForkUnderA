import { test } from "node:test";
import assert from "node:assert/strict";
import { fx, push, read, being, everSeen, addReadings, judgeCases, missile, trigger, bomb, flipScenario } from "../src/flipcases.mjs";
import { readPk3 } from "../src/udmf.mjs";

const look = { run: () => [], wait: 1, reads: [read.feet()] };
const flip = flipScenario({ name: "x", strings: ["ZXShot"], cases: { one: [look, { console: "+crouch", tics: 5 }], two: [look, look] }, decorate: missile("ZXShot", ""), body: "  Speed 2" });

test("the mirrored room is the upright one turned over about height 0, its 3D floor too", () => {
  const up = flip.buildRoom(false).sectors, rev = flip.buildRoom(true).sectors;
  assert.deepEqual(rev.map((s) => [s.heightfloor + 0, s.heightceiling + 0]), up.map((s) => [0 - s.heightceiling, 0 - s.heightfloor]));
});

test("a side turns a box's z over by its height, and speeds by their sign", () => {
  const words = (mirrored) => flip.side(mirrored).spawn(0, "ZXShot", 0, 0, 10, 8, [0, 0, 4]);
  assert.ok(words(false).includes(fx(10)) && words(false).includes(fx(4)));
  assert.ok(words(true).includes(fx(-18)) && words(true).includes(fx(-4)));
  assert.throws(() => flip.side(false).S("ZXNone"), /no string ZXNone/);
});

test("each step that runs words has its own script number", () => {
  assert.deepEqual(flip.scripts.map((s) => [s.name, s.i]), [["one", 0], ["two", 0], ["two", 1]]);
  assert.equal(new Set(flip.scripts.map((s) => s.number)).size, 3);
});

test("the file holds both maps, the scenario's classes and the player that can be flipped", () => {
  const files = readPk3(flip.buildPk3());
  assert.ok(["maps/MAP01.wad", "maps/MAP02.wad"].every((name) => files.some((f) => f.name === name)));
  const text = files.find((f) => f.name === "decorate.txt").data.toString();
  for (const has of ["Actor ZXShot", "Actor ZXBody : DoomPlayer", "  Speed 2", "Actor ZXFlipGravity"]) assert.ok(text.includes(has), has);
});

test("the DECORATE makers give the lives, deaths and actions asked for", () => {
  assert.match(missile("A", "  +STICKY"), /\+STICKY[^]*BAL1 A -1[^]*BAL1 B -1/);
  assert.match(missile("A", "", { spawn: 25, death: "TNT1 A 1" }), /BAL1 A 25[^]*TNT1 A 1/);
  assert.match(trigger("B", "A_Pain"), /Pickup:\s+TNT1 A 0 A_Pain/);
  assert.match(bomb("C", "1, 2, 3"), /A_Explode\(1, 2, 3\)/);
});

test("a read taken with everSeen keeps its highest, any other stands on its own", () => {
  const list = [];
  for (const v of [0, 1, 0]) addReadings(list, "kicked", v, undefined, 1, everSeen(["kicked"]).ever);
  for (const v of [3, 3]) addReadings(list, "feet", v);
  assert.deepEqual(list.map(([what, v]) => [what, v]), [["kicked", 1], ["feet", 3], ["feet", 3]]);
});

test("being gives a read what it must be, and leaves the rest", () => {
  assert.deepEqual(being(["feet", push(0), "back", "show", 1], 32), ["feet", push(0), "back", "show", 1, 32]);
});

test("cases are judged by both sides' difference, by what a reading must be, and by what was read at all", () => {
  const judge = (up, rev) => judgeCases(["a"], { a: up }, { a: rev })[0].off;
  assert.deepEqual(judge([["feet", 10]], [["feet", 10.01]]), []);
  assert.deepEqual(judge([["feet", 10]], [["feet", 12.5]]), ["feet 10 upright, 12.5 reversed"]);
  assert.deepEqual(judge([["slid", 82.6, 1]], [["slid", 82.9, 1]]), []);
  assert.deepEqual(judge([["feet", 0, undefined, 32]], [["feet", 0, undefined, 32]]), ["feet 0 on both, not 32"]);
  assert.deepEqual(judge([["feet", 32, undefined, 32]], [["feet", 32, undefined, 32]]), []);
  assert.deepEqual(judge([["vz", 5], ["vx", 1]], [["actors of ZXFired", 0]]), ["vz read upright, actors of ZXFired reversed", "vx read upright, nothing reversed"]);
});
