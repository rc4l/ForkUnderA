// [Doruk-Aksoy] xfloorfollow's map and its judge of the copy's 3D floor blends.
import { test } from "node:test";
import assert from "node:assert/strict";
import { buildXFloorFollowWad, counterStat, filledPerFill, judgeXFloorFollow, STILL } from "../scenarios/xfloorfollow.mjs";
import { readWad, parseUdmf } from "../src/udmf.mjs";

test("xfloorfollow's map sets a 3D floor on each platform and moves the first", () => {
  const wad = readWad(buildXFloorFollowWad());
  const map = parseUdmf(wad.find((l) => l.name === "TEXTMAP").data.toString("latin1"));
  const lines = map.linedefs || map.linedef, sectors = map.sectors || map.sector;
  const sets = lines.filter((l) => l.special === 160);
  assert.equal(sets.length, STILL + 1);
  assert.deepEqual([...new Set(sets.map((l) => l.arg0))].sort((a, b) => a - b), Array.from({ length: STILL + 1 }, (_, i) => 10 + i));
  assert.ok(sectors.some((s) => s.id === 30 && s.heightfloor === 64));
  assert.ok(wad.some((l) => l.name === "BEHAVIOR"));
});

test("counterStat reads a named counter's field, or null without it", () => {
  const text = '[{"name":"copy/xfloors_blended","unit":"sectors","available":true,"mean":0.5,"max":1},{"name":"copy/xfloors_filled","available":false,"max":0}]';
  assert.equal(counterStat(text, "copy/xfloors_blended"), 1);
  assert.equal(counterStat(text, "copy/xfloors_blended", "mean"), 0.5);
  assert.equal(counterStat(text, "copy/xfloors_filled"), null);
  assert.equal(counterStat("Unknown command", "copy/xfloors_blended"), null);
});

test("filledPerFill divides the sectors filled by the fills over the same frames", () => {
  const row = (name, mean) => ({ name, available: true, mean, max: mean });
  assert.equal(filledPerFill(JSON.stringify([row("copy/xfloors_filled", 0.2), row("copy/xfloor_fills", 0.25)])), 0.8);
  assert.equal(filledPerFill(JSON.stringify([row("copy/xfloors_filled", 0.2)])), null);
  assert.equal(filledPerFill(JSON.stringify([row("copy/xfloors_filled", 0), row("copy/xfloor_fills", 0)])), null);
});

test("judgeXFloorFollow passes a held copy blending and filling at most one and fails the rest", () => {
  const held = { found: true, blends: 400, differed: 0, text: "" };
  const fills = { found: true, walked: 120, differed: 0, first: "" };
  const ok = { report: held, fills, most: 1, perFill: 0.9 };
  assert.equal(judgeXFloorFollow("vk", ok).failed, 0);
  assert.equal(judgeXFloorFollow("vk", { ...ok, most: 0 }).failed, 1);
  assert.match(judgeXFloorFollow("vk", { ...ok, most: 3 }).line, /blended 3/);
  assert.match(judgeXFloorFollow("vk", { ...ok, perFill: 9 }).line, /copied 9\.00 3D floor sectors on average/);
  assert.equal(judgeXFloorFollow("vk", { ...ok, perFill: 0 }).failed, 1);
  assert.match(judgeXFloorFollow("vk", { ...ok, perFill: null }).line, /copy\/xfloor_fills/);
  assert.equal(judgeXFloorFollow("vk", { ...ok, report: { ...held, differed: 3 } }).failed, 1);
  assert.equal(judgeXFloorFollow("vk", { ...ok, report: { ...held, found: false } }).failed, 1);
  assert.match(judgeXFloorFollow("vk", { ...ok, fills: { ...fills, differed: 2, first: "3D floor copy of sector 10" } }).line, /missed 2 changes, the first 3D floor copy of sector 10/);
  assert.equal(judgeXFloorFollow("vk", { ...ok, fills: { ...fills, walked: 0 } }).failed, 1);
  assert.equal(judgeXFloorFollow("vk", { ...ok, most: null }).failed, 1);
});
