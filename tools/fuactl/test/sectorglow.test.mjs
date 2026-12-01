import { test } from "node:test";
import assert from "node:assert/strict";
import { CASES, BANDS, COLUMNS, mapName, buildGlowPk3, readBands, judgeBands } from "../uzdoom/glowparity.mjs";
import { readPk3 } from "../src/udmf.mjs";

test("the glow parity pk3 holds a map per case, the glowing flat's GLDEFS and the post", () => {
  const files = readPk3(buildGlowPk3()).map((f) => f.name);
  for (let i = 0; i < CASES.length; i++) assert.ok(files.includes(`maps/${mapName(i)}.wad`), mapName(i));
  for (const f of ["gldefs.txt", "decorate.txt", "textures/ZXGLOW.png", "sprites/ZXPSA0.png"]) assert.ok(files.includes(f), f);
  assert.equal(CASES.filter((c) => c.acs).length, 3);
});

test("bands are read per column and held to UZDoom's within the tolerance", () => {
  const read = readBands({ w: 100, h: 100, channels: 3, colorType: 2, data: Buffer.alloc(100 * 100 * 3, 100) });
  assert.equal(read.wall.length, BANDS.length);
  assert.deepEqual(read.post[0], [100, 100, 100]);
  assert.deepEqual(Object.keys(read), Object.keys(COLUMNS));
  assert.deepEqual(judgeBands(read, read), []);
  const off = JSON.parse(JSON.stringify(read));
  off.wall[3] = [200, 10, 10];
  assert.match(judgeBands(read, off).join(), /wall band 3 200,10,10 against UZDoom's/);
});

test("the netgame: the script's glows on the server, then every machine's held to it, a late joiner included", async () => {
  const { CASES: NET, STARTS, glowOf, judgeMachine, judgeNetplay, buildNetGlowWad } = await import("../scenarios/netsectorglow.mjs");
  assert.equal(STARTS.length, 3);
  assert.ok(buildNetGlowWad().length > 0);
  const rows = (glows) => [{ i: 0, glow: [0, 0, 0, 0] }, ...glows.map((g, k) => ({ i: k + 1, glow: g.split(",").map(Number) }))];
  const want = NET.map((c) => c.glow);
  assert.deepEqual(glowOf(rows(want)), want);
  assert.deepEqual(glowOf(null), NET.map(() => null));
  assert.deepEqual(judgeMachine(want, want), []);
  const member = (role, glows) => ({ role, c: { rpc: async () => ({ sectors: rows(glows) }) } });
  const deps = (joiner) => ({ exec: async () => "", waitTics: async () => {}, join: async () => member("latejoin", joiner) });
  const good = await judgeNetplay({ server: member("server", want), clients: [member("player", want)] }, "MAP01 lan", {}, deps(want));
  assert.equal(good.failed, 0, good.line);
  const none = NET.map(() => "0,0,0,0");
  const bad = await judgeNetplay({ server: member("server", want), clients: [member("player", want)] }, "MAP01 lan", {}, deps(none));
  assert.match(bad.line, /the late joiner: ACS SetSectorGlow's red floor holds 0,0,0,0, not 16711680,64,0,0/);
  const unset = await judgeNetplay({ server: member("server", none), clients: [] }, "MAP01 lan", {}, deps(none));
  assert.match(unset.line, /the server: ACS SetSectorGlow's red floor holds 0,0,0,0/);
});
