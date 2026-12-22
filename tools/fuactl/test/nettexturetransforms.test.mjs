import { test } from "node:test";
import assert from "node:assert/strict";
import { CHECKS, CALLS, WALLS, BLOCKS, buildNetTextureMap, buildNetTextureWad, judgeServer, judgeMachine, judgeNetplay } from "../scenarios/nettexturetransforms.mjs";
import { SPECIAL } from "../src/doomnums.mjs";
import { readWad } from "../src/udmf.mjs";

// [Doruk-Aksoy] The rows a server holding every check would give, by side and sector index.
function goodRows(map) {
  const sides = new Map(), sectors = new Map();
  const row = (rows, i, base) => rows.get(i) ?? rows.set(i, { i, ...structuredClone(base) }).get(i);
  for (const c of CHECKS) {
    const r = c.wall ? row(sides, map.sides[c.wall], { scales: [1, 1, 1, 1, 1, 1], offsets: [0, 0, 0, 0, 0, 0] })
      : row(sectors, map.sectors[c.block], { scale: [1, 1, 1, 1], rotation: [0, 0], offsets: [0, 0, 0, 0] });
    c.at.forEach((k, j) => { r[c.field][k] = c.field === "rotation" ? (c.want[j] + 360) % 360 : c.want[j]; });
  }
  return { sides, sectors };
}

test("each wall and block is found in the map, and the script calls every special it names", () => {
  const map = buildNetTextureMap();
  for (const edge of Object.keys(WALLS)) assert.equal(map.m.lines.find((l) => l.sidefront === map.sides[edge]).id, WALLS[edge].id);
  assert.equal(map.sectors.length, BLOCKS.length);
  BLOCKS.forEach((b, i) => assert.equal(map.m.sectors[map.sectors[i]].id, b.tag));
  const specials = new Set(CALLS.map(([s]) => s));
  for (const name of ["Line_SetTextureOffset", "Line_SetTextureScale", "Sector_SetFloorPanning", "Sector_SetCeilingPanning", "Sector_SetFloorScale2",
    "Sector_SetCeilingScale2", "Sector_SetRotation"]) assert.ok(specials.has(SPECIAL[name]), name);
  const text = map.m.textmap();
  assert.match(text, /rotationceiling = 33\.3/);
  assert.match(text, /scalex_mid = -1\.5/);
});

test("the wad holds the map and its script", () => {
  assert.deepEqual(readWad(buildNetTextureWad()).map((l) => l.name), ["MAP01", "TEXTMAP", "BEHAVIOR", "ENDMAP"]);
});

test("the server passes holding each value, a rotation a whole turn round included, and fails a lost fraction or a missing row", () => {
  const map = buildNetTextureMap();
  const good = goodRows(map);
  assert.deepEqual(judgeServer(good.sides, good.sectors, map), []);
  const north = good.sides.get(map.sides.north);
  north.offsets[2] = 10;
  assert.match(judgeServer(good.sides, good.sectors, map).join(), /fractional middle is 10, -3.25, not 10.5, -3.25/);
  north.offsets[2] = 10.5;
  good.sectors.get(map.sectors[4]).rotation[1] = 33;
  assert.match(judgeServer(good.sides, good.sectors, map).join(), /fractional rotations is 22.5, 33, not 22.5, 33.3/);
  good.sectors.delete(map.sectors[4]);
  assert.match(judgeServer(good.sides, good.sectors, map).join(), /fractional rotations is , , not/);
});

test("a machine passes holding the server's rows and names each field that differs", () => {
  const map = buildNetTextureMap();
  const server = goodRows(map);
  const copy = goodRows(map);
  assert.deepEqual(judgeMachine(copy.sides, copy.sectors, server), []);
  copy.sides.get(map.sides.east).scales[0] = 0.6;
  copy.sectors.get(map.sectors[3]).rotation = [45, 330.5];
  const faults = judgeMachine(copy.sides, copy.sectors, server);
  assert.equal(faults.length, 2);
  assert.match(faults[0], new RegExp(`side ${map.sides.east}'s scales 0.6,1.5`));
  assert.match(faults[1], /rotation 45,330.5, not the server's 45,330/);
  copy.sides.delete(map.sides.east);
  assert.match(judgeMachine(copy.sides, copy.sectors, server).join(), /scales missing, offsets missing/);
});

test("the net judge runs script 2, then holds every client and a late joiner to the server", async () => {
  const map = buildNetTextureMap();
  const good = goodRows(map);
  const asRows = (rows) => [...rows.values()];
  const machine = (c, role, rows = good) => ({ c: { name: c, rpc: async (cmd) => (cmd === "world.sidestate" ? { sides: asRows(rows.sides) } : { sectors: asRows(rows.sectors) }) }, role });
  const lost = goodRows(map);
  lost.sectors.get(map.sectors[0]).offsets[0] = 3;
  const set = { server: machine("server", "server"), clients: [machine("p1", "player"), machine("o1", "observer")] };
  const sent = [];
  const deps = { exec: async (c, text) => sent.push(`${c.name}:${text}`), waitTics: async () => {}, join: async () => machine("late", "latejoin", lost) };
  const r = await judgeNetplay(set, "MAP01 lan", {}, deps);
  assert.deepEqual(sent, ["server:puke 2"]);
  assert.equal(r.failed, 1, r.line);
  assert.match(r.line, /sector \d+'s offsets 3,-0.5/);
  const fine = await judgeNetplay(set, "MAP01 lan", {}, { ...deps, join: async () => machine("late", "latejoin") });
  assert.equal(fine.failed, 0, fine.line);
});
