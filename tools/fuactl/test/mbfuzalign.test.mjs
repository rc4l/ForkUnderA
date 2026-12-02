// [Doruk-Aksoy] The UZDoom-alignment scenario: its map, patch and checks, and its bolt reading.
import test from "node:test";
import assert from "node:assert/strict";
import { DECORATE, DEHACKED, CHECKS, TID, BOLT_SPEED, buildUzAlignMap, buildUzAlignPk3, boltSpeed, judgeBolt, judgeClientBolts, judgeLaunch, judgeNetplay } from "../scenarios/mbfuzalign.mjs";

test("the pk3 holds the shooter, the closer-checker, the massacre spawner and the frame-0 thing", () => {
  for (const s of ['A_MonsterProjectile("ZxBolt"', "A_JumpIfCloser(103", 'A_SpawnObject("ZxSpawned"']) assert.ok(DECORATE.includes(s), s);
  for (const s of ["FRAME 1121 = JumpIfHealthBelow", "Args2 = 100000", "FRAME 10 = NoiseAlert"]) assert.ok(DEHACKED.includes(s), s);
  assert.ok(DECORATE.includes('A_SpawnItemEx("ZxHeard")'));
  const text = buildUzAlignPk3().toString("latin1");
  for (const s of ["maps/MAP01.wad", "dehacked.txt", "cvarinfo.txt"]) assert.ok(text.includes(s), s);
  const m = buildUzAlignMap();
  assert.equal(m.things.filter((t) => t.id === TID.nulled).length, 1);
  assert.ok(m.sectors.some((s) => s.heightfloor === 128));
  assert.ok(m.sectors.some((s) => s.heightfloor === 0 && s.heightceiling === 0), "the listener's pillar is solid");
  assert.equal(m.things.filter((t) => t.type === 20374).length, 1);
});

test("boltSpeed reads the bolt's speed, preferring a mirror, and judgeBolt holds it to the Speed", () => {
  assert.equal(boltSpeed([]), null);
  const b = boltSpeed([{ c: "ZxBolt", vx: 1, vy: 1, vz: 1 }, { c: "ZxBolt", vx: 6, vy: 0, vz: 8, mirror: 1 }]);
  assert.deepEqual(b, { speed: 10, climbs: true });
  assert.deepEqual(judgeBolt(b), []);
  assert.deepEqual(judgeBolt(null), ["no ZxBolt was fired"]);
  assert.deepEqual(judgeBolt({ speed: 10.087, climbs: false }), ["the bolt does not climb toward the target on the ledge", `the bolt flies at 10.087, not its Speed ${BOLT_SPEED}`]);
});

// [Doruk-Aksoy] A fake engine whose bolt flies at `speed` and whose counter reads `value`.
const fake = (speed, value) => ({
  waitTics: async () => {},
  rows: async () => [{ c: "ZxBolt", netid: 5, vx: speed, vy: 0, vz: 0.01 }],
  exec: async (c, text) => (text === "zx_uzalign" ? `"zx_uzalign" is "${value}"` : ""),
});

test("judgeLaunch passes UZDoom's bolt and checks and names a failing one", async () => {
  assert.equal((await judgeLaunch("c", null, "MAP01 vk", {}, fake(10, 1))).failed, 0);
  const bad = await judgeLaunch("c", null, "MAP01 vk", {}, fake(10.2, 1 + 2));
  assert.match(bad.line, /flies at 10\.200/);
  assert.match(bad.line, new RegExp(CHECKS[0][0]));
});

test("judgeNetplay judges the server's counter and every member's bolt", async () => {
  const set = { server: { c: "s", role: "server" }, clients: [{ c: "p", role: "player", player: 0 }] };
  assert.equal((await judgeNetplay(set, "MAP01 lan", fake(10, 1))).failed, 0);
});

test("judgeClientBolts holds a client's bolt to the server's exact velocity, a snapshot's quarter units refused", () => {
  const server = [{ c: "ZxBolt", netid: 7, vx: 9.912, vy: 0, vz: 1.322 }];
  assert.deepEqual(judgeClientBolts(server, [{ c: "ZxBolt", netid: 7, vx: 9.912, vy: 0, vz: 1.322 }]), []);
  assert.deepEqual(judgeClientBolts(server, [{ c: "ZxBolt", netid: 7, vx: 10, vy: 0, vz: 1.25 }]), ["bolt 7 at (10, 0, 1.25), the server's (9.912, 0, 1.322)"]);
  assert.deepEqual(judgeClientBolts(server, [{ c: "ZxBolt", netid: 7, vx: 10.5, vy: 0, vz: 1.322 }]), ["bolt 7 at (10.5, 0, 1.322), the server's (9.912, 0, 1.322)"]);
  assert.deepEqual(judgeClientBolts(server, [{ c: "ZxBolt", netid: 8, vx: 9.912, vy: 0, vz: 1.322 }]), ["holds none of the server's bolts"]);
});
