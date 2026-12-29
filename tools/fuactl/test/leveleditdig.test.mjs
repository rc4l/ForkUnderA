import test from "node:test";
import assert from "node:assert/strict";
import { buildMap, judgeLaunch, WANT } from "../scenarios/leveleditdig.mjs";
import { BOXES, SIDES, VANTAGES } from "../scenarios/leveleditdigpictures.mjs";

const said = (script) => [...WANT[script].map(([what, value]) => `GEO ${what} ${value}`)].join("\n");

test("the hall and the room beside it share one open line", () => {
  const open = buildMap().lines.filter((l) => l.sideback !== undefined);
  assert.equal(open.length, 1);
});

test("a launch passes when every depth is its rule's, and names one that is not", async () => {
  const run = (text = said) => judgeLaunch({}, {}, "vk", [], { exec: async (_c, line) => (line.startsWith("puke") ? text(line.split(" ")[1]) : ""), waitTics: async () => {}, waitInLevel: async () => {} });
  assert.equal((await run()).failed, 0);
  assert.match((await run((script) => said(script).replace("GEO depth 80", "GEO depth 48"))).line, /960 depth is depth 48, not 80/);
});

test("the pictures compare each way of making the level with the patched one", () => {
  const names = SIDES.map((s) => s.name);
  for (const box of Object.values(BOXES.MAP01)) for (const side of box.pair ?? ["patched", "whole"]) assert.ok(names.includes(side));
  assert.equal(new Set(VANTAGES.map((v) => v.name)).size, VANTAGES.length);
});
