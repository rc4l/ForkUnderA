import { test } from "node:test";
import assert from "node:assert/strict";
import { IMP, IMPS_X, buildNoAttackMap, buildNoAttackWad, judgeHealth } from "../scenarios/udmfnoattack.mjs";
import { readWad } from "../src/udmf.mjs";

test("only MAP01's cage is noattack, and the cage's lines block monsters", () => {
  assert.match(buildNoAttackMap(true).textmap(), /noattack = true;/);
  assert.doesNotMatch(buildNoAttackMap(false).textmap(), /noattack/);
  const m = buildNoAttackMap(true);
  assert.equal(m.lines.filter((l) => l.blockmonsters).length, 4);
  assert.equal(m.things.filter((t) => t.type === IMP).length, IMPS_X.length);
});

test("the wad holds both maps", () => {
  const names = readWad(buildNoAttackWad()).map((l) => l.name);
  assert.deepEqual(names.filter((n) => /^MAP/.test(n)), ["MAP01", "MAP02"]);
});

test("MAP01 wants the player untouched and MAP02 hurt", () => {
  assert.deepEqual(judgeHealth("MAP01", 100), []);
  assert.match(judgeHealth("MAP01", 80).join(), /attacked from their noattack sector, leaving the player at 80/);
  assert.deepEqual(judgeHealth("MAP02", 40), []);
  assert.match(judgeHealth("MAP02", 100).join(), /proves nothing/);
  assert.deepEqual(judgeHealth("MAP01", undefined), ["the player is missing"]);
});
