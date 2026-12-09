// [Kaori-Chani] The weapon spawns scenario: its weapon's casings and mark, its configs, and the
// judge of each lane's casings on the other client against the server's shots.
import test from "node:test";
import assert from "node:assert/strict";
import { WEAPON, MARK, CASINGS, CLASSES, SHOTS, DECORATE, CONFIGS, buildWeaponSpawnsPk3,
  laneFaults, countsText } from "../scenarios/netweaponspawns.mjs";

const each = (n, mark = n) => ({ [MARK]: mark,
  ...Object.fromEntries(CASINGS.map((c) => [c.cls, n])) });

test("a lane passes when the observer holds each casing once per server shot", () => {
  assert.deepEqual(laneFaults("single", SHOTS, each(SHOTS), each(SHOTS, 0)), []);
  assert.deepEqual(laneFaults("held", null, each(4), each(4, 0)), []);
});

test("a lost or doubled casing is a fault, by its place in the weapon", () => {
  const seen = { ...each(5, 0), ZxCasingHead: 0, ZxCasingFirst: 0, ZxCasingFlash: 6 };
  assert.deepEqual(laneFaults("single", 5, each(5), seen), [
    "the observer lost 5 of the single lane's 5 Fire head casings",
    "the observer lost 5 of the single lane's 5 first Fire state casings",
    "the observer doubled 1 of the single lane's 5 Flash casings"]);
});

test("the server's shots validate the fixture, exactly for single shots, two or more held", () => {
  assert.deepEqual(laneFaults("single", 5, each(0, 4), each(4, 0)),
    ["the server fired 4 shots in the single lane, not 5, so the fixture is invalid"]);
  assert.deepEqual(laneFaults("held", null, each(1, 1), each(1, 0)),
    ["the server fired 1 shots in the held lane, not two or more, so the fixture is invalid"]);
  assert.deepEqual(laneFaults("held", null, {}, {}).length, 1);
});

test("the counts line lists each machine's classes by lane", () => {
  assert.equal(countsText([["single", [["the server", { [MARK]: 5 }], ["x", each(5, 0)]]]]),
    "single the server 5/0/0/0/0, x 0/5/5/5/5");
});

test("the weapon spawns each casing client-side and the mark on the server alone", () => {
  for (const c of CASINGS)
    assert.ok(DECORATE.includes(`"${c.cls}", 0, 0, 32, 0, 0, 0, 0, SXF_CLIENTSIDE)`), c.cls);
  assert.ok(DECORATE.includes(`"${MARK}", 0, 0, 32, 0, 0, 0, 0)`));
  assert.ok(DECORATE.includes(`actor ${WEAPON} : Weapon`));
  assert.equal(CLASSES.length, CASINGS.length + 1);
  assert.deepEqual(CONFIGS.map((c) => c.name), ["legacy", "snap3"]);
  assert.equal(CONFIGS[1].serverCvars.fua_snap_nolegacy, 3);
  assert.ok(buildWeaponSpawnsPk3().toString("latin1").includes("decorate.txt"));
});
