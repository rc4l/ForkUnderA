import { test } from "node:test";
import assert from "node:assert/strict";
import { CASES, SPRITE_REGIONS, SKY_REGIONS, mapName, regionsOf, buildFogPk3, readColours, judgeColours } from "../uzdoom/fogdensityparity.mjs";
import { REGIONS } from "../uzdoom/sectorlightparity.mjs";
import { readPk3 } from "../src/udmf.mjs";

test("the fog density parity pk3 holds a map per case, the grey texture and the fuzzy sprite", () => {
  const files = readPk3(buildFogPk3()).map((f) => f.name);
  for (let i = 0; i < CASES.length; i++) assert.ok(files.includes(`maps/${mapName(i)}.wad`), mapName(i));
  for (const f of ["textures/ZXGRAY.png", "sprites/ZXFZA0.png", "decorate.txt"]) assert.ok(files.includes(f), f);
  assert.equal(CASES.filter((c) => c.acs !== undefined).length, 2);
  assert.equal(regionsOf(CASES.find((c) => c.fuzzy)), SPRITE_REGIONS);
  assert.equal(regionsOf(CASES.find((c) => c.skybox)), SKY_REGIONS);
  assert.equal(regionsOf(CASES[0]), REGIONS);
});

test("colours are read per region and held to UZDoom's within the tolerance", () => {
  const read = readColours({ w: 100, h: 100, channels: 3, colorType: 2, data: Buffer.alloc(100 * 100 * 3, 90) }, SKY_REGIONS);
  assert.deepEqual(Object.keys(read), Object.keys(SKY_REGIONS));
  assert.deepEqual(read.near, [90, 90, 90]);
  assert.deepEqual(judgeColours(read, read), []);
  const off = { ...read, skywall: [90, 120, 90] };
  assert.match(judgeColours(read, off).join(), /skywall 90,120,90 against UZDoom's 90,90,90/);
});

test("the netgame: the map's densities, the script's on the server, then every machine's held to it, a late joiner included", async () => {
  const { CASES: NET, STARTS, densityOf, judgeMachine, judgeNetplay, buildNetFogWad } = await import("../scenarios/netsectorfogdensity.mjs");
  assert.equal(STARTS.length, 3);
  assert.ok(buildNetFogWad().length > 0);
  const rows = (densities) => [{ i: 0, fogDensity: 0 }, ...densities.map((d, k) => ({ i: k + 1, fogDensity: d }))];
  const map = NET.map((c) => c.udmf / 2), want = NET.map((c) => c.want);
  assert.deepEqual(densityOf(rows(want)), want);
  assert.deepEqual(densityOf(null), NET.map(() => null));
  assert.deepEqual(judgeMachine(want, want), []);
  // [Doruk-Aksoy] The server reads the map's densities, then the script's after puke 2.
  const server = () => { let calls = 0; return { role: "server", c: { rpc: async () => ({ sectors: rows(calls++ === 0 ? map : want) }) } }; };
  const member = (role, densities) => ({ role, c: { rpc: async () => ({ sectors: rows(densities) }) } });
  const deps = (joiner) => ({ exec: async () => "", waitTics: async () => {}, join: async () => member("latejoin", joiner) });
  const good = await judgeNetplay({ server: server(), clients: [member("player", want)] }, "MAP01 lan", {}, deps(want));
  assert.equal(good.failed, 0, good.line);
  const bad = await judgeNetplay({ server: server(), clients: [member("player", want)] }, "MAP01 lan", {}, deps(map));
  assert.match(bad.line, /the late joiner: ACS SetFogDensity's 300 holds 0, not 150/);
  const unset = await judgeNetplay({ server: member("server", map), clients: [] }, "MAP01 lan", {}, deps(map));
  assert.match(unset.line, /the server: ACS SetFogDensity's 300 holds 0, not 150/);
});
