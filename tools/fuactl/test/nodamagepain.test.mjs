import { test } from "node:test";
import assert from "node:assert/strict";
import { readWad } from "../src/udmf.mjs";
import { buildNoDamagePainWad, itemAmount, judgeNoDamagePain } from "../scenarios/nodamagepain.mjs";

test("the wad holds the map, a NODAMAGE target whose pain and death give items, and a blaster beside it", () => {
  const lumps = readWad(buildNoDamagePainWad());
  assert.deepEqual(lumps.map((l) => l.name).slice(0, 2), ["MAP01", "TEXTMAP"]);
  const decorate = lumps.find((l) => l.name === "DECORATE").data.toString("latin1");
  assert.match(decorate, /actor ZXNoDamageTarget 31118\s*\{[^}]*\+NODAMAGE[^}]*PainChance 256/);
  assert.match(decorate, /Pain:\s+TNT1 A 0 A_RadiusGive\("ZXPainHit"/);
  assert.match(decorate, /Death:\s+TNT1 A 0 A_RadiusGive\("ZXNoDamageDied"/);
  assert.match(decorate, /A_Explode\(40, 96, 0\)/);
  const map = lumps.find((l) => l.name === "TEXTMAP").data.toString("latin1");
  assert.match(map, /type = 31118;/);
  assert.match(map, /type = 31119;/);
});

test("itemAmount reads an item's amount from printinv, and 0 when the player has none", () => {
  const text = "Pistol #3 (1/1)\nZXPainHit #7 (6/1000000)\n";
  assert.equal(itemAmount(text, "ZXPainHit"), 6);
  assert.equal(itemAmount(text, "ZXNoDamageDied"), 0);
  assert.equal(itemAmount(undefined, "ZXPainHit"), 0);
});

test("the verdict passes only a target that felt the blasts and never died", () => {
  assert.deepEqual(judgeNoDamagePain("MAP01 vk", { hits: 0, died: false }),
    { line: "FAIL MAP01 vk: the NODAMAGE target entered its Pain state 0 time(s) while blasted every 10 tics", failed: 1 });
  assert.equal(judgeNoDamagePain("MAP01 vk", { hits: 2, died: false }).failed, 1);
  assert.deepEqual(judgeNoDamagePain("MAP01 vk", { hits: 7, died: true }),
    { line: "FAIL MAP01 vk: the NODAMAGE target died, so its blasts did damage", failed: 1 });
  assert.deepEqual(judgeNoDamagePain("MAP01 vk", { hits: 7, died: false }),
    { line: "PASS MAP01 vk: the NODAMAGE target entered its Pain state 7 times and never died", failed: 0 });
});
