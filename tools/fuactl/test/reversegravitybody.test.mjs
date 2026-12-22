import { test } from "node:test";
import assert from "node:assert/strict";
import { ALL_CASES, SCRIPTS, buildRoom, buildBodyPk3, side, judge } from "../scenarios/reversegravitybody.mjs";
import { readPk3 } from "../src/udmf.mjs";

test("the mirrored room is the upright one turned over about height 0, its 3D floor too", () => {
  const up = buildRoom(false).sectors, rev = buildRoom(true).sectors;
  assert.deepEqual(rev.map((s) => [s.heightfloor + 0, s.heightceiling + 0]), up.map((s) => [0 - s.heightceiling, 0 - s.heightfloor]));
  assert.ok(readPk3(buildBodyPk3()).some((f) => f.name === "maps/MAP02.wad"));
});

test("a side turns a box's z over by its height, and speeds by their sign", () => {
  const z = (mirrored) => side(mirrored).spawn(0, "ZXShot", 0, 0, 10, 8, [0, 0, 4]);
  assert.ok(z(false).includes(10 * 65536) && z(false).includes(4 * 65536));
  assert.ok(z(true).includes(-18 * 65536) && z(true).includes(-4 * 65536));
});

test("each step that runs words has its own script number", () => {
  assert.equal(new Set(SCRIPTS.map((s) => s.number)).size, SCRIPTS.length);
  assert.equal(SCRIPTS.length, Object.values(ALL_CASES).flat().filter((s) => s.run).length);
});

const readings = (over = {}) => Object.fromEntries(Object.keys(ALL_CASES).map((name) => [name, over[name] ?? [["damage", 10, undefined]]]));

test("cases that read the same mirror, and one that does not is named with both readings", () => {
  assert.ok(judge(readings(), readings()).every((j) => j.off.length === 0));
  const bad = judge(readings(), readings({ "a tall hit height, shots": [["damage", 12.5, undefined]] })).filter((j) => j.off.length);
  assert.deepEqual(bad, [{ name: "a tall hit height, shots", off: ["damage 10 upright, 12.5 reversed"] }]);
});

test("a reading with its own closeness is held to that", () => {
  const slid = (x) => readings({ "killed while sliding": [["slid to", x, 1]] });
  assert.ok(judge(slid(82.6), slid(82.9)).every((j) => j.off.length === 0));
  assert.equal(judge(slid(82.6), slid(158.7)).filter((j) => j.off.length).length, 1);
});
