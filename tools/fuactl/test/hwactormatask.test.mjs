// [Doruk-Aksoy] The early pair template: its pk3 carries every shader and image GLDEFS names, the actor given a material is never in view, and each material has the counter its case needs.
import test from "node:test";
import assert from "node:assert/strict";
import { readPk3 } from "../src/udmf.mjs";
import { buildHwActorMatAskPk3, GLDEFS, STRINGS, COUNTER, VANTAGES, BEHIND, HOLD_TICS } from "../scenarios/hwactormatask.mjs";

const files = () => Object.fromEntries(readPk3(buildHwActorMatAskPk3()).map((f) => [f.name, f.data.toString("latin1")]));

test("the pk3 holds every shader and image GLDEFS names", () => {
  const f = files();
  for (const [, lump] of GLDEFS.matchAll(/Shader "([^"]+)"/g)) assert.ok(lump in f, lump);
  for (const [, image] of GLDEFS.matchAll(/Texture "\w+" "(\w+)"/g)) assert.ok(`graphics/${image}.png` in f, image);
  for (const name of ["maps/MAP01.wad", "decorate.txt", "sprites/ZXBSA0.png", "textures/ZXWALL.png"]) assert.ok(name in f, name);
});

test("the actor given a material stands behind the player, so no frame draws it", () => {
  const at = VANTAGES[0].at;
  assert.equal(at.angle, 90);
  assert.ok(BEHIND.y < at.y);
  assert.equal(BEHIND.x, at.x);
});

test("only the taken material is given by a script, only one is prewarmed, and every material is counted", () => {
  assert.deepEqual(STRINGS, ["zxtaken"]);
  const prewarmed = [...GLDEFS.matchAll(/fua_Material "(\w+)" \{[^}]*fua_Prewarm/g)].map((m) => m[1]);
  assert.deepEqual(prewarmed, ["zxpre"]);
  for (const [, name] of GLDEFS.matchAll(/fua_Material "(\w+)" \{[^}]*\}/g)) {
    assert.match(GLDEFS, new RegExp(`fua_Material "${name}" \\{[^}]*fua_OverTextureShader`), name);
    assert.ok(COUNTER.some((c) => c.command === `fua_dg_pairs ${name}`), name);
  }
  // [Doruk-Aksoy] A wall shader beside the sprite's, which the prewarmed material must leave alone.
  assert.match(GLDEFS, /HardwareShader Texture ZXWALL/);
  assert.ok(COUNTER.some((c) => c.command === "fua_dg_pairs zxpre" && c.ceiling === 1));
  assert.ok(COUNTER.some((c) => c.command === "fua_dg_pairs zxidle" && c.ceiling === 0));
  assert.ok(HOLD_TICS >= 35 * 5);
});
