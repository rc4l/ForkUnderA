// [Doruk-Aksoy] The MBF smart-move scenario: its maps, its reading of fua_dev_smartmove and its judges.
import test from "node:test";
import assert from "node:assert/strict";
import { MAPS, MAPINFO, buildCorridor, buildSmartMovePk3, HAZARD_SEGMENTS, LIFT_SEGMENTS, turnCounts, judgeTurns, judgeAgreement, judgeLaunch, judgeNetplay, REACH, LIFT_TAG } from "../scenarios/mbfsmartmove.mjs";

test("every map has its walker, the corridor's sectors and only its own compat flag", () => {
  const text = buildSmartMovePk3().toString("latin1");
  for (const s of ["maps/MAP06.wad", "+AVOIDHAZARDS", "+STAYONLIFT", "mapinfo.txt"]) assert.ok(text.includes(s), s);
  assert.match(MAPINFO, /map MAP03 "MAP03"\n\{\n {2}compat_avoidhazards = 1\n\}/);
  assert.match(MAPINFO, /map MAP06 "MAP06"\n\{\n {2}compat_stayonlift = 1\n\}/);
  assert.match(MAPINFO, /map MAP01 "MAP01"\n\{\n\}/);
  const hazard = buildCorridor(HAZARD_SEGMENTS, "ZxHazardWalker");
  assert.equal(hazard.sectors.length, HAZARD_SEGMENTS.length + 1);
  assert.equal(hazard.sectors.filter((s) => s.hurtmonsters).length, 3);
  assert.equal(hazard.lines.filter((l) => l.blockmonsters).length, 1);
  assert.equal(hazard.lines.filter((l) => l.special === 62 && l.repeatspecial).length, 1);
  const lift = buildCorridor(LIFT_SEGMENTS, "ZxLiftWalker");
  assert.equal(lift.sectors.filter((s) => s.id === LIFT_TAG).length, 6);
  assert.deepEqual(lift.things.filter((t) => t.type === 20342).map((t) => t.x), [128]);
});

test("turnCounts reads the probe's line, or null without one", () => {
  assert.deepEqual(turnCounts("x\nfua_dev_smartmove: lift 2 hazard 3\n"), { lift: 2, hazard: 3 });
  assert.equal(turnCounts("Unknown command"), null);
});

test("judgeTurns wants turns only where the map expects them, and a walker that came far enough", () => {
  assert.deepEqual(judgeTurns("MAP01", { hazard: 2, lift: 0 }, 900), []);
  assert.deepEqual(judgeTurns("MAP01", { hazard: 0, lift: 1 }, 900), ["ZxHazardWalker never turned for a hazard", "ZxHazardWalker turned 1 times for a lift"]);
  assert.deepEqual(judgeTurns("MAP05", { hazard: 0, lift: 0 }, REACH.lift - 1), [`ZxWalker reached x ${REACH.lift - 1}, short of ${REACH.lift}`]);
  assert.deepEqual(judgeTurns("MAP06", null, 900), ["fua_dev_smartmove printed nothing"]);
  assert.equal(Object.keys(MAPS).length, 6);
});

test("judgeAgreement takes a client's mirror over its legacy copy and allows a step", () => {
  const server = [{ c: "ZxWalker", x: 100, y: 100 }];
  assert.deepEqual(judgeAgreement("ZxWalker", server, [{ c: "ZxWalker", x: 0, y: 0 }, { c: "ZxWalker", x: 104, y: 100, mirror: 1 }]), []);
  assert.deepEqual(judgeAgreement("ZxWalker", server, [{ c: "ZxWalker", x: 120, y: 100 }]), ["ZxWalker at (120, 100), the server's at (100, 100)"]);
  assert.deepEqual(judgeAgreement("ZxWalker", server, []), ["no ZxWalker on the client"]);
  assert.deepEqual(judgeAgreement("ZxWalker", [], server), ["no ZxWalker on the server"]);
});

// [Doruk-Aksoy] A fake engine whose walker stands at `x` and whose probe prints `probe`.
const fake = (x, probe) => ({ waitTics: async () => {}, exec: async () => probe, rows: async () => [{ c: "ZxHazardWalker", x, y: 128 }, { c: "ZxWalker", x, y: 128 }] });

test("judgeLaunch passes a map whose walker turned as expected and names what failed", async () => {
  const pass = await judgeLaunch(null, null, "MAP01 vk", {}, fake(900, "fua_dev_smartmove: lift 0 hazard 2"));
  assert.equal(pass.failed, 0);
  assert.match(pass.line, /^PASS MAP01 vk: ZxHazardWalker turned 2 times for hazards and 0 for lifts/);
  const fail = await judgeLaunch(null, null, "MAP02 vk", {}, fake(900, "fua_dev_smartmove: lift 0 hazard 1"));
  assert.equal(fail.failed, 1);
  assert.match(fail.line, /^FAIL MAP02 vk: ZxWalker turned 1 times for a hazard/);
});

test("judgeNetplay judges the server's counts and each client's walker after the kill", async () => {
  const set = { server: { c: "s", role: "server" }, clients: [{ c: "p", role: "player", player: 0 }] };
  const r = await judgeNetplay(set, "MAP01 lan", { ...fake(900, "fua_dev_smartmove: lift 0 hazard 1"), map: "MAP01" });
  assert.equal(r.failed, 0, r.line);
  const bad = await judgeNetplay(set, "MAP01 lan", { ...fake(900, "fua_dev_smartmove: lift 0 hazard 0") });
  assert.equal(bad.failed, 1);
  assert.match(bad.line, /the server: ZxHazardWalker never turned for a hazard/);
});
