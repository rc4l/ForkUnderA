import { test } from "node:test";
import assert from "node:assert/strict";
import { buildNodeHoleWad, SUBSECTORS } from "../scenarios/nodehole.mjs";
import { readWad } from "../src/udmf.mjs";

const lump = readWad(buildNodeHoleWad()).find((l) => l.name === "ZNODES").data;
const area = (p) => p.reduce((s, [x, y], i) => { const [a, b] = p[(i + 1) % p.length]; return s + x * b - a * y; }, 0) / 2;

test("the subsectors cover the room but for the hole, each clockwise", () => {
  const areas = SUBSECTORS.map(area);
  assert.ok(areas.every((a) => a < 0));
  assert.equal(-areas.reduce((a, b) => a + b, 0), 1024 * 1024 - 256 * 256);
});

test("only the hole's four edges are minisegs without a partner", () => {
  assert.equal(lump.toString("latin1", 0, 4), "XGLN");
  let o = 4 + 4;
  o += 4 + lump.readUInt32LE(o) * 8;
  const subs = lump.readUInt32LE(o);
  o += 4 + subs * 4;
  const edges = lump.readUInt32LE(o);
  o += 4;
  let loose = 0, walls = 0;
  for (let i = 0; i < edges; i++, o += 11) {
    const partner = lump.readUInt32LE(o + 4), line = lump.readUInt16LE(o + 8);
    if (line !== 0xffff) walls++;
    else if (partner === 0xffffffff) loose++;
  }
  assert.equal(subs, 4);
  assert.equal(loose, 4);
  assert.equal(walls, 8);
  assert.equal(lump.readUInt32LE(o), 3);
  assert.equal(o + 4 + 3 * 32, lump.length);
});
