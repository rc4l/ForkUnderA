// [Doruk-Aksoy] The DeHackEd BOUNCES scenario: its patch, its map and its judges, offline, on a server and in UZDoom.
import test from "node:test";
import assert from "node:assert/strict";
import fs from "node:fs";
import { CHECKS, CONFIGS, COUNTER_CVAR, DEHACKED, TID, UZDOOM_CHAIN, buildDehBounceMap, buildDehBouncePk3, judgeLaunch, judgeNetplay, runInUzdoom } from "../scenarios/mbfdehbounce.mjs";
import { tempDir } from "../src/tempdir.mjs";

const BOUNCES = 0x20000000;

test("the patch gives BOUNCES to a pool thing by number, a run-time thing, one with its own see state and the Imp", () => {
  assert.equal(Number(/Thing 164\n.*\nBits = (-?\d+)/.exec(DEHACKED)[1]) & BOUNCES, BOUNCES);
  assert.equal(DEHACKED.match(/BOUNCES/g).length, 3);
  assert.ok(DEHACKED.indexOf("First moving frame") < DEHACKED.indexOf("Bits = BOUNCES+NOGRAVITY", DEHACKED.indexOf("Thing 165")));
});

test("the map stands each thing under the TID its checks read, and the pk3 carries the patch", () => {
  const things = buildDehBounceMap().things;
  for (const tid of Object.values(TID)) {
    assert.equal(things.filter((t) => t.id === tid).length, 1);
    assert.equal(CHECKS.filter(([, , [at]]) => at === tid).length, 2);
  }
  const text = buildDehBouncePk3().toString("latin1");
  for (const s of ["maps/MAP01.wad", "dehacked.txt", "cvarinfo.txt"]) assert.ok(text.includes(s), s);
});

test("the netgame runs at legacy level 3", () => {
  assert.deepEqual(CONFIGS.map((c) => c.serverCvars.fua_snap_nolegacy), [3]);
});

const printed = (value) => `"${COUNTER_CVAR}" is "${value}"`;
const deps = (value) => ({ waitTics: async () => {}, exec: async () => printed(value) });

test("the judges pass a clean counter and name what failed", async () => {
  assert.equal((await judgeLaunch("c", null, "MAP01 vk", {}, deps(1))).failed, 0);
  const bad = await judgeLaunch("c", null, "MAP01 vk", {}, deps(3));
  assert.equal(bad.failed, 1);
  assert.ok(bad.line.includes(CHECKS[0][0]), bad.line);
  const set = { server: { c: "s" }, clients: [] };
  assert.equal((await judgeNetplay(set, "MAP01 snap3", deps(1))).failed, 0);
  assert.match((await judgeNetplay(set, "MAP01 snap3", deps(0))).line, /the server: the checks never ran/);
});

test("UZDoom runs the same pk3 and is read from its log", () => {
  const dir = tempDir("mbfdehbounce-test-");
  let asked;
  const r = runInUzdoom({ dir, run: (o) => { asked = o; return printed(1); } });
  assert.equal(r.failed, 0);
  assert.equal(asked.chain, UZDOOM_CHAIN);
  assert.deepEqual(fs.readFileSync(asked.pk3), buildDehBouncePk3());
  assert.equal(runInUzdoom({ dir, run: () => "" }).failed, 1);
});
