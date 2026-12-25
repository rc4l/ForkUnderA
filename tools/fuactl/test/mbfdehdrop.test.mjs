// [Doruk-Aksoy] The DeHackEd drop scenario: its patch, its map, its script and its judges, offline and on a server.
import test from "node:test";
import assert from "node:assert/strict";
import { CHECKS, CONFIGS, COUNTER_CVAR, DEHACKED, DECORATE, STOCK_GIB, STRINGS, TID, buildDehDropMap, buildDehDropPk3, judgeLaunch, judgeNetplay, killScript } from "../scenarios/mbfdehdrop.mjs";
import { PCD } from "../src/acs.mjs";
import { SPECIAL } from "../src/doomnums.mjs";

test("the patch calls Fall in two frames of one gib sequence, and before a stock one in the other", () => {
  assert.equal(DEHACKED.match(/ = Fall/g).length, 3);
  assert.equal(DEHACKED.match(/Exploding frame = 1100/g).length, 2);
  assert.ok(DEHACKED.includes(`Next frame = ${STOCK_GIB}\n`));
  assert.equal(DECORATE.match(/A_NoBlocking/g).length, 2);
});

test("the map stands one monster under each TID, and the pk3 carries the patch", () => {
  const things = buildDehDropMap().things;
  for (const tid of Object.values(TID)) assert.equal(things.filter((t) => t.id === tid).length, 1);
  const text = buildDehDropPk3().toString("latin1");
  for (const s of ["maps/MAP01.wad", "dehacked.txt", "decorate.txt", "cvarinfo.txt"]) assert.ok(text.includes(s), s);
});

test("the script gibs each monster, raises the zombie, gibs it again, then counts every item checked", () => {
  const words = killScript();
  const calls = (special) => words.filter((w, i) => w === special && [PCD.LSPEC1 + 1, PCD.LSPEC1 + 2].includes(words[i - 1])).length;
  assert.equal(calls(SPECIAL.Thing_Damage), 5);
  assert.equal(calls(SPECIAL.Thing_Raise), 1);
  assert.equal(words.filter((w) => w === PCD.THINGCOUNTNAME).length, CHECKS.length);
  for (const [, , name] of CHECKS) assert.ok(STRINGS.includes(name), name);
});

test("the netgame runs at legacy level 3", () => {
  assert.deepEqual(CONFIGS.map((c) => c.serverCvars.fua_snap_nolegacy), [3]);
});

const deps = (value) => ({ waitTics: async () => {}, exec: async () => `"${COUNTER_CVAR}" is "${value}"` });

test("the judges pass a clean counter and name what failed", async () => {
  assert.equal((await judgeLaunch("c", null, "MAP01 vk", {}, deps(1))).failed, 0);
  const bad = await judgeLaunch("c", null, "MAP01 vk", {}, deps(3));
  assert.equal(bad.failed, 1);
  assert.ok(bad.line.includes(CHECKS[0][0]), bad.line);
  const set = { server: { c: "s" }, clients: [] };
  assert.equal((await judgeNetplay(set, "MAP01 snap3", deps(1))).failed, 0);
  assert.match((await judgeNetplay(set, "MAP01 snap3", deps(0))).line, /the server: the checks never ran/);
});
