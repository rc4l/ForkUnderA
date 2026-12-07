import { test } from "node:test";
import assert from "node:assert/strict";
import { readWad, parseUdmf } from "../src/udmf.mjs";
import { buildHitboxXrayWad, judgeHitboxXray, PILLAR, AT } from "../scenarios/hitboxxray.mjs";
import { MIN_DRAWN, MAX_HIDDEN } from "../scenarios/hitboxonetic.mjs";

test("the wad holds two rooms no line joins, the player in one and a sprite-less pillar in the other", () => {
  const lumps = readWad(buildHitboxXrayWad());
  const map = parseUdmf(lumps.find((l) => l.name === "TEXTMAP").data.toString("latin1"));
  assert.equal(map.sector.length, 2);
  assert.ok(map.linedef.every((l) => l.sideback === undefined || l.sideback === -1), "every line is one-sided");
  const pillar = map.thing.find((t) => t.type === PILLAR);
  assert.ok(pillar.y > 448, "the pillar stands in the far room");
  assert.equal(map.thing.find((t) => t.type === 1).y, AT.y);
  const decorate = lumps.find((l) => l.name === "DECORATE").data.toString("latin1");
  assert.match(decorate, new RegExp(`actor ZXSealedPillar ${PILLAR}`));
  assert.match(decorate, /Spawn:\s+TNT1 A -1/);
});

test("the verdict passes a box drawn with xray on and hidden by the wall with it off", () => {
  assert.match(judgeHitboxXray("MAP01 vk", { on: 0, off: 0 }).line,
    /^FAIL MAP01 vk: the sealed room's box is not drawn \(0 magenta pixels with cl_fua_hitbox_xray 1\)/);
  assert.equal(judgeHitboxXray("MAP01 vk", { on: MIN_DRAWN - 1, off: 0 }).failed, 1);
  assert.match(judgeHitboxXray("MAP01 vk", { on: 900, off: MAX_HIDDEN + 1 }).line, /still drawn with cl_fua_hitbox_xray 0/);
  assert.deepEqual(judgeHitboxXray("MAP01 vk", { on: 900, off: 0 }),
    { line: "PASS MAP01 vk: the sealed room's box drawn (900 magenta pixels), and hidden with the option off (0)", failed: 0 });
});
