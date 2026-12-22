// [Doruk-Aksoy] The over-texture material template: its pk3 carries every image and shader GLDEFS names, each shaded actor has a reference, and each check pairs two steps over an actor in the row.
import test from "node:test";
import assert from "node:assert/strict";
import { readPk3 } from "../src/udmf.mjs";
import { buildHwActorMatOverPk3, GLDEFS, SHADERS, STRINGS, STEPS, CHECKS, ACTOR_BOXES, ROW, BOXES } from "../scenarios/hwactormatover.mjs";

const files = () => Object.fromEntries(readPk3(buildHwActorMatOverPk3()).map((f) => [f.name, f.data.toString("latin1")]));

test("the pk3 holds every shader and image GLDEFS names", () => {
  const f = files();
  for (const [, lump] of GLDEFS.matchAll(/Shader "([^"]+)"/g)) assert.ok(lump in f, lump);
  for (const name of Object.keys(SHADERS)) assert.ok(GLDEFS.includes(`"shaders/${name}.fp"`), name);
  for (const [, image] of GLDEFS.matchAll(/Texture "\w+" "(\w+)"/g)) assert.ok(`graphics/${image}.png` in f, image);
  for (const name of ["maps/MAP01.wad", "decorate.txt", "modeldef.txt", "models/cube.kvx", "sprites/ZXBSA0.png", "sprites/ZXPLA0.png", "sprites/ZXWDA0.png", "graphics/ZXSKIN.png"])
    assert.ok(name in f, name);
});

test("each material a script names is declared, the over ones flagged and the references not", () => {
  for (const name of STRINGS) assert.match(GLDEFS, new RegExp(`fua_Material "${name}"`));
  for (const a of ROW.filter((r) => r.want)) {
    assert.match(GLDEFS, new RegExp(`fua_Material "${a.over}" \\{[^}]*fua_OverTextureShader`), a.over);
    assert.doesNotMatch(GLDEFS, new RegExp(`fua_Material "${a.want}" \\{[^}]*fua_OverTextureShader`), a.want);
  }
});

test("the base and the material name the same helper, macro and global, and the wide pair is past the 8 layers", () => {
  for (const name of [/float hash12\(/, /#define GAIN/, /const float tint/]) {
    assert.match(SHADERS.base, name);
    assert.match(SHADERS.over, name);
  }
  const lines = (material) => [...GLDEFS.match(new RegExp(`${material}[^\\n]*`))[0].matchAll(/Texture "/g)].length;
  assert.ok(lines("ZXWDA0") + lines('"zxwide"') > 8);
  assert.ok(lines("ZXBSA0") + lines('"zxover"') <= 8);
  assert.match(SHADERS.broken, /#ifdef FUA_OVER_TEXTURE_SHADER/);
});

test("each check pairs two steps the run takes over an actor in the row, and the boxes run left to right", () => {
  const order = STEPS.map((s) => s.name);
  for (const [name, { tid, pair }] of Object.entries(CHECKS)) {
    assert.ok(pair[0] !== pair[1] && pair.every((s) => order.includes(s)), name);
    assert.ok(ROW.some((a) => a.tid === tid), name);
    assert.deepEqual(BOXES.MAP01[name].box, ACTOR_BOXES[tid]);
  }
  for (const a of ROW.filter((r) => r.want)) assert.ok(Object.values(CHECKS).some((c) => c.tid === a.tid && c.pair.join() === "want,over"), a.tid);
  const lefts = ROW.map((a) => ACTOR_BOXES[a.tid][0]);
  assert.deepEqual(lefts, [...lefts].sort((a, b) => a - b));
  for (const box of Object.values(ACTOR_BOXES)) assert.ok(box[0] > 0 && box[2] < 1 && box[0] < box[2] && box[1] < box[3], box.join());
});

test("pairs are held back for a step before they are let in, with an actor first shaded then", () => {
  const order = STEPS.map((s) => s.name);
  const held = STEPS.find((s) => s.name === "held").commands, over = STEPS.find((s) => s.name === "over").commands;
  assert.ok(held.includes("fua_dg_pair_hold 1") && held.includes("puke 2") && over.includes("fua_dg_pair_hold 0"));
  assert.ok(order.indexOf("want") < order.indexOf("before") && order.indexOf("before") < order.indexOf("held") && order.indexOf("held") < order.indexOf("over"));
  // [Doruk-Aksoy] Each held look is a plain material unlike the pair's reference, so keeping it and taking the pair differ.
  for (const a of ROW.filter((r) => r.before)) {
    assert.notEqual(a.before, a.want);
    assert.doesNotMatch(GLDEFS, new RegExp(`fua_Material "${a.before}" \\{[^}]*fua_OverTextureShader`));
    assert.ok(Object.values(CHECKS).some((c) => c.tid === a.tid && c.pair.join() === "before,held" && c.ceiling));
    assert.ok(Object.values(CHECKS).some((c) => c.tid === a.tid && c.pair.join() === "held,over" && c.floor));
  }
  const flipped = STEPS.find((s) => s.name === "flipped");
  assert.ok(order.indexOf("over") < order.indexOf("flipped") && flipped.commands.includes("toggle fua_dg_spirv_optimize"));
  for (const a of ROW.filter((r) => r.over === "zxover")) assert.ok(Object.values(CHECKS).some((c) => c.tid === a.tid && c.pair.join() === "over,flipped" && c.ceiling), a.tid);
  const fresh = ROW.filter((r) => r.over && !r.want);
  assert.equal(fresh.length, 1);
  assert.ok(Object.values(CHECKS).some((c) => c.tid === fresh[0].tid && c.pair.join() === "plain,held" && c.ceiling));
  assert.ok(Object.values(CHECKS).some((c) => c.tid === fresh[0].tid && c.pair.join() === "held,over" && c.floor));
});
