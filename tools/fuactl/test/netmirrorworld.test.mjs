import { test } from "node:test";
import assert from "node:assert/strict";
import { readPk3, readWad } from "../src/udmf.mjs";
import { buildNetMirrorWorldPk3, rowsOf, judgeA, judgeB, judgeC, judgeD, judgeE, judgeShots,
  CONFIGS, BARRELS, SHOTS } from "../scenarios/netmirrorworld.mjs";

test("netmirrorworld's map carries its scripts, and it runs level 3 against level 2", () => {
  const files = readPk3(buildNetMirrorWorldPk3());
  assert.deepEqual(files.map((f) => f.name), ["maps/MAP01.wad"]);
  const lumps = readWad(files[0].data).map((l) => l.name);
  assert.deepEqual(lumps, ["MAP01", "TEXTMAP", "BEHAVIOR", "ENDMAP"]);
  const levels = CONFIGS.map((c) => [c.level, c.serverCvars.fua_snap_nolegacy]);
  assert.deepEqual(levels, [[3, 3], [3, 3], [2, 2]]);
  assert.ok(CONFIGS.every((c) => c.clientCvars.cl_clientsidepuffs === 1));
});

test("netmirrorworld reads each tag's rows of numbers", () => {
  const text = "x\nmwa 0 65 1 65 1 1 1\nmwa 1 -2\nmwab 3\n";
  assert.deepEqual(rowsOf(text, "mwa"), [[0, 65, 1, 65, 1, 1, 1], [1, -2]]);
  assert.deepEqual(rowsOf(undefined, "mwc"), []);
});

test("netmirrorworld's part A wants each barrel the activator, then found by its net id", () => {
  const ok = [0, 1, 2].map((i) => [i, 65 + i, 1, 65 + i, 1, 1, 1]);
  assert.deepEqual(judgeA(ok), []);
  assert.deepEqual(judgeA(ok.slice(1)), ["A: barrel 0 logged nothing"]);
  const level3 = [0, 1, 2].map((i) => [i, 65 + i, 0, 0, 0, 0, 0]);
  assert.equal(judgeA(level3).length, 6);
  assert.match(judgeA(level3)[0], /activator read class 0, net id 0/);
});

test("netmirrorworld judges counts, a trace, a stale handle and a fresh barrel", () => {
  const n = BARRELS.length;
  assert.deepEqual(judgeC([[n, 1, n, n]], n), []);
  assert.match(judgeC([[0, 0, 0, 0]], n)[0], /ThingCountName 0/);
  assert.deepEqual(judgeC([], n), ["C: logged nothing"]);
  assert.deepEqual(judgeD([[4]]), []);
  assert.match(judgeD([[3]])[0], /hit type 3/);
  assert.deepEqual(judgeE([[1048577, 1]], [[0]]), []);
  assert.match(judgeE([[1048577, 1]], [[1]])[0], /handle read 1/);
  assert.deepEqual(judgeE([[0, 0]], [[0]]), ["E: the handle by net id was 0, valid 0"]);
  assert.deepEqual(judgeE([], [[0]]), ["E: logged no handle"]);
  assert.deepEqual(judgeB([[70, 1, 70]]), []);
  assert.match(judgeB([[70, 0, 0]])[0], /class 0, net id 0/);
});

test("netmirrorworld's pistol part wants every shot traced and the same monster hit", () => {
  const hit = (i) => (i < 3 ? 70 : -1);
  const agreeing = Array.from({ length: SHOTS }, (_, n) => ({ n, server: hit(n), client: hit(n) }));
  assert.deepEqual(judgeShots(agreeing, 0.9), []);
  const blind = agreeing.map((s) => ({ ...s, client: -1 }));
  assert.match(judgeShots(blind, 0.9).join(), /hit the same on 0 of the server's 3/);
  const allMissed = agreeing.map((s) => ({ ...s, server: -1, client: -1 }));
  assert.deepEqual(judgeShots(allMissed, 0.9), ["D: the server's shots hit no zombieman"]);
  const untraced = agreeing.map((s) => ({ ...s, client: null }));
  assert.match(judgeShots(untraced, 0.9).join(), /traced 0 of 8/);
});
