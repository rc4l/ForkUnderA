// [Kaori-Chani] The marine-sprite scenario: its marine and script, its configs, and the judge of
// each machine's drawn sprite against the server's.
import test from "node:test";
import assert from "node:assert/strict";
import { PCD, SCRIPT } from "../src/acs.mjs";
import { MARINE, MARINE_ED, MARINE_TID, PCD_SETMARINESPRITE, SOURCE, PLAIN, WANT, MARINE_SPOT,
  STRINGS, SCRIPTS, CONFIGS, buildMarineMap, buildMarinePk3, spriteOf, serverFaults,
  clientFaults, isJudged } from "../scenarios/netmarinesprite.mjs";

test("the dormant marine stands west of the starts, facing them", () => {
  const things = buildMarineMap().things;
  const marines = things.filter((t) => t.type === MARINE_ED);
  assert.deepEqual(marines.map((m) => [m.x, m.y, m.angle, m.id, m.dormant]),
    [[...MARINE_SPOT, 0, MARINE_TID, true]]);
  const starts = things.filter((t) => t.type >= 1 && t.type <= 4);
  assert.equal(starts.length, 4);
  for (const s of starts) assert.ok(s.x > MARINE_SPOT[0]);
  assert.ok(!buildMarinePk3().toString("latin1").includes("decorate.txt"), "the stock marine");
});

test("script 1 gives the marine the imp's sprite by its TID and the class's string", () => {
  assert.equal(PCD_SETMARINESPRITE, 249);
  assert.deepEqual(STRINGS, [SOURCE]);
  assert.deepEqual(SCRIPTS.map((s) => [s.number, s.type, s.flags ?? 0]), [[1, SCRIPT.CLOSED, 0]]);
  assert.deepEqual(SCRIPTS[0].code, [PCD.PUSHNUMBER, MARINE_TID, PCD.PUSHNUMBER, 0,
    PCD_SETMARINESPRITE, PCD.TERMINATE]);
});

test("the configs are legacy, recorded, then level 3, judged", () => {
  assert.deepEqual(CONFIGS.map((c) => c.name), ["legacy", "snap3"]);
  assert.deepEqual(CONFIGS.map((c) => c.serverCvars.fua_snap_nolegacy), [0, 3]);
  assert.deepEqual(CONFIGS.map(isJudged), [false, true]);
  assert.equal(isJudged({ serverCvars: { fua_snap_nolegacy: "3" } }), true, "--matrix's string");
  assert.equal(isJudged({ serverCvars: { fua_snap: 0, fua_snap_nolegacy: "3" } }), false,
    "--matrix's level over the legacy config");
});

test("a machine's marine sprite is its row's four letters, null without one", () => {
  assert.equal(spriteOf([{ c: "DoomImp", sprite: "TROOA" }, { c: MARINE, sprite: "TROOB" }]),
    WANT);
  assert.equal(spriteOf([{ c: "DoomImp", sprite: "TROOA" }]), null);
  assert.equal(spriteOf(undefined), null);
});

test("the server passes plain then the imp's, and faults each other drawing", () => {
  assert.deepEqual(serverFaults(PLAIN, WANT), []);
  assert.deepEqual(serverFaults(null, WANT), [`it lists no ${MARINE}`]);
  assert.match(serverFaults(WANT, WANT)[0], /before the script, not PLAY/);
  assert.match(serverFaults(PLAIN, PLAIN)[0], /after the script, not TROO/);
});

test("a client passes drawing the imp's at level 3, and legacy is only recorded", () => {
  assert.deepEqual(clientFaults(WANT, true), []);
  assert.match(clientFaults(PLAIN, true)[0], /as PLAY, not TROO as the server did/);
  assert.deepEqual(clientFaults(null, true), [`it lists no ${MARINE}`]);
  assert.deepEqual(clientFaults(PLAIN, false), []);
});
