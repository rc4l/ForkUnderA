// [Doruk-Aksoy] The eventscripts scenario's files, expected lines and launches.
import test from "node:test";
import assert from "node:assert/strict";
import { buildEventsPk3, buildMap, compareEventScripts, event, linesOf, LISTED, mapinfo, NO_PREMOD, ORDER, pointers, RUNS, sameLines, spawnDraws, TID } from "../scenarios/eventscripts.mjs";

test("the files hold both libraries, two maps and the lists given", () => {
  const plain = buildEventsPk3(), listed = buildEventsPk3(LISTED);
  for (const name of ["acs/evtone.o", "acs/evttwo.o", "maps/MAP01.wad", "maps/MAP02.wad", "LOADACS.txt"]) assert.ok(plain.includes(name), name);
  assert.ok(!plain.includes("fua_eventscript"));
  assert.ok(listed.length > plain.length);
  assert.match(mapinfo(LISTED), /fua_eventscript = "40", "GAMEEVENT_CHAT"/);
  assert.equal(NO_PREMOD.length, ORDER.length);
});

test("the map has every actor a script names", () => {
  const ids = buildMap().things.map((t) => t.id);
  for (const tid of [TID.POST, TID.SECOND, TID.SHOT, TID.KILLED, TID.SHOOTER, TID.OTHER]) assert.ok(ids.includes(tid), String(tid));
});

test("the fixture's lines are read out of a log, without a clientside script's class", () => {
  assert.deepEqual(linesOf("zxev one40 11 5 10\nother zxev\nzxcs 11 5 10 class ZXEventPost\r\n"), ["ev one40 11 5 10", "cs 11 5 10"]);
  assert.deepEqual(event(11, 5, 10, ["one40", "cs"]), ["ev one40 11 5 10", "cs 11 5 10"]);
  assert.equal(pointers("now", "one40", [1, 2, 3]), "ptr now one40 1 2 3");
});

test("another order, a missing line and an extra one are faults", () => {
  assert.deepEqual(sameLines("x", ["a", "b"], ["a", "b"]), []);
  for (const got of [["b", "a"], ["a"], ["a", "b", "b"]]) assert.equal(sameLines("x", got, ["a", "b"]).length, 1);
});

test("the draws of a trace are the SpawnActor stream's alone, from its first tic to its last", () => {
  assert.equal(spawnDraws("5 r 99367074:9 37247403:20\n6 r 37247403:21\n7 r 99367074:11\n9 r 99367074:15\n"), 6);
  assert.equal(spawnDraws("5 r 99367074:20\n7 r 99367074:6\n"), 6);
  assert.equal(spawnDraws("5 r 99367074:9\n"), 0);
  assert.equal(spawnDraws("5 r 37247403:20\n"), null);
});

test("a launch that cannot start fails its own line and stops nothing else", async () => {
  const ports = new Set();
  const r = await compareEventScripts({ port: 9000, configs: RUNS.slice(0, 3) }, { launch: async (o) => { ports.add(o.port); throw new Error("no engine"); } });
  assert.equal(r.failed, 3);
  assert.deepEqual(r.lines, RUNS.slice(0, 3).map((x) => `FAIL ${x.name}: no engine`));
  assert.deepEqual([...ports].sort(), [9000, 9001]);
});
