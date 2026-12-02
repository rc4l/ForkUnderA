import { test } from "node:test";
import assert from "node:assert/strict";
import { CASES, READS, UZDOOM_READS, UZDOOM_CHAIN, buildDestructibleMap, buildScript, buildDestructibleWad, parseReads, judgeReads } from "../scenarios/destructible.mjs";
import { PCD } from "../src/acs.mjs";

test("every case has a room, a spot and its reads, and the script logs each read after its actions", () => {
  const m = buildDestructibleMap();
  assert.equal(m.things.filter((t) => t.type === 9001).length, CASES.length);
  assert.equal(UZDOOM_READS.length, READS.length);
  const script = buildScript();
  assert.ok(script.every(Number.isInteger));
  assert.equal(script.at(-1), PCD.TERMINATE);
  assert.ok(buildDestructibleWad().length > 0 && UZDOOM_CHAIN.includes("puke 1"));
  // [Doruk-Aksoy] The death and damage specials' lines let the map spot (no player) set them off.
  for (const c of CASES.filter((k) => k.north && (k.north.deathspecial || k.north.damagespecial))) assert.equal(c.north.monsteractivate, true, c.name);
  // [Doruk-Aksoy] The missile falling onto the floor leaves from above it.
  assert.ok(m.things.some((t) => t.type === 9001 && t.height === 48));
  // [Doruk-Aksoy] A sector action and a 3D floor's control line where their cases ask.
  assert.ok(m.things.some((t) => t.type === 9600));
  assert.ok(m.lines.some((l) => l.special === 160));
});

test("the reads are parsed from the log, floors in map units, and held to UZDoom's", () => {
  const raw = READS.map(({ r }, k) => (r.kind === "floor" ? UZDOOM_READS[k] * 65536 : UZDOOM_READS[k]));
  const got = parseReads(`noise health ${raw.join(" ")}`);
  assert.deepEqual(got, UZDOOM_READS);
  assert.deepEqual(judgeReads(got), []);
  assert.equal(parseReads("nothing"), null);
  assert.match(judgeReads(null).join(), /logged no numbers/);
  assert.match(judgeReads([1], null).join(), /no UZDoom reference/);
  const off = UZDOOM_READS.slice();
  off[0] = 100;
  assert.match(judgeReads(off).join(), /a hitscan on a wall: line 100 is 100, not UZDoom's 90/);
});

test("the netgame: the server's healths and floor, then each machine's held to the server's, a late joiner included", async () => {
  const { WANT, viewOf, judgeMachine, judgeNetplay, buildNetDestructibleWad } = await import("../scenarios/netdestructible.mjs");
  assert.ok(buildNetDestructibleWad().length > 0);
  const lineRows = (h) => [{ i: 0, health: 0 }, { i: 1, health: h[0] }, { i: 2, health: h[1] }];
  const sectorRows = (floorHealth, blockFloor) => [{ i: 0, floor: 0, health: [floorHealth, 0, 0] }, { i: 1, floor: blockFloor, health: [0, 0, 0] }];
  assert.deepEqual(viewOf(lineRows(WANT.lineHealth), sectorRows(WANT.roomFloorHealth, WANT.blockFloor)), WANT);
  assert.deepEqual(viewOf(null, null), { lineHealth: [null, null], roomFloorHealth: null, blockFloor: null });
  assert.deepEqual(judgeMachine(WANT, WANT), []);
  const member = (role, lines, sectors) => ({ role, c: { rpc: async (cmd) => (cmd === "world.linestate" ? { lines } : { sectors }) } });
  const good = { lines: lineRows(WANT.lineHealth), sectors: sectorRows(WANT.roomFloorHealth, WANT.blockFloor) };
  const stale = { lines: lineRows([30, 30]), sectors: sectorRows(40, 0) };
  const deps = (j) => ({ exec: async () => "", waitTics: async () => {}, join: async () => member("latejoin", j.lines, j.sectors) });
  const pass = await judgeNetplay({ server: member("server", good.lines, good.sectors), clients: [member("player", good.lines, good.sectors)] }, "MAP01 lan", {}, deps(good));
  assert.equal(pass.failed, 0, pass.line);
  const fail = await judgeNetplay({ server: member("server", good.lines, good.sectors), clients: [] }, "MAP01 lan", {}, deps(stale));
  assert.match(fail.line, /the late joiner: the grouped lines hold 30,30, not 0,0/);
  assert.match(fail.line, /the room's floor holds 40 health, not 25/);
});

test("the cost bench spawns ten blasts a tic from a second's walk on three maps", async () => {
  const { MAPS, BLASTS_PER_TIC, TICS, blastSpots, buildBlastScript, buildCostWad, meanMs } = await import("../scenarios/destructiblecost.mjs");
  assert.equal(MAPS.length, 3);
  assert.equal(blastSpots().length, BLASTS_PER_TIC * TICS);
  const script = buildBlastScript();
  assert.equal(script.filter((w) => w === 149).length >= BLASTS_PER_TIC * TICS, true);
  assert.ok(buildCostWad().length > 0);
  assert.equal(meanMs([{ name: "sim/x", mean: 0.5 }], "sim/x"), 0.5);
  assert.equal(meanMs([], "sim/x"), 0);
  assert.equal(meanMs(null, "sim/x"), 0);
});
