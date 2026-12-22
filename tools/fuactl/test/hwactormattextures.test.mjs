// [Doruk-Aksoy] The actor material textures template: its pk3 carries every image and shader GLDEFS names, each check pairs two steps over an actor in the row, and the hosted pass judges a client's pictures and tables.
import test from "node:test";
import assert from "node:assert/strict";
import { readPk3 } from "../src/udmf.mjs";
import { buildHwActorMatTexturesPk3, GLDEFS, SHADERS, STRINGS, STEPS, CHECKS, ACTOR_BOXES, ROW, BOXES } from "../scenarios/hwactormattextures.mjs";
import { NET_STEPS, judgeClientPictures, materialLines, DECLARED } from "../scenarios/netactormattextures.mjs";

const files = () => Object.fromEntries(readPk3(buildHwActorMatTexturesPk3()).map((f) => [f.name, f.data.toString("latin1")]));

test("the pk3 holds every shader and image GLDEFS names but the one it names to be refused", () => {
  const f = files();
  for (const [, lump] of GLDEFS.matchAll(/Shader "([^"]+)"/g)) assert.ok(lump in f, lump);
  assert.equal(Object.keys(SHADERS).length, [...GLDEFS.matchAll(/Shader "/g)].length);
  for (const [, image] of GLDEFS.matchAll(/Texture "\w+" "(\w+)"/g)) assert.equal(`graphics/${image}.png` in f, image !== "ZXNOSUCH", image);
  for (const name of ["maps/MAP01.wad", "decorate.txt", "modeldef.txt", "models/cube.kvx", "sprites/ZXASA0.png", "sprites/ZXLYA0.png"]) assert.ok(name in f, name);
  assert.equal(DECLARED, [...GLDEFS.matchAll(/fua_Material "/g)].length);
});

test("every material a script names is declared, and the art's name is the first of its own", () => {
  for (const name of STRINGS.filter((s) => s !== "none")) assert.match(GLDEFS, new RegExp(`fua_Material "${name}"`));
  assert.ok(GLDEFS.indexOf('"MagArt" "ZXHALF"') < GLDEFS.indexOf('"MagArt" "ZXGRN"'));
  assert.match(SHADERS.tex, /texture\(MagArt, vTexCoord\.st \* vec2\(2\.0, 1\.0\)\)/);
});

test("each check pairs two steps the run takes over an actor in the row, and the boxes run left to right", () => {
  const order = STEPS.map((s) => s.name);
  for (const [name, { tid, pair }] of Object.entries(CHECKS)) {
    assert.ok(pair[0] !== pair[1] && pair.every((s) => order.includes(s)), name);
    assert.ok(ROW.some((a) => a.tid === tid), name);
    assert.deepEqual(BOXES.MAP01[name].box, ACTOR_BOXES[tid]);
  }
  const lefts = ROW.map((a) => ACTOR_BOXES[a.tid][0]);
  assert.deepEqual(lefts, [...lefts].sort((a, b) => a - b));
  assert.deepEqual(NET_STEPS.map((s) => s.name), order);
});

// [Doruk-Aksoy] A frame of one colour, as decodePNG gives one.
const flat = (rgb, w = 64, h = 36) => { const data = Buffer.alloc(w * h * 3); for (let i = 0; i < w * h; i++) data.set(rgb, i * 3); return { w, h, channels: 3, data }; };

test("a client's pictures pass where the pairs agree and differ as asked, and fail without a capture", () => {
  const grey = flat([128, 128, 128]), magenta = flat([255, 0, 255]);
  const boxes = { same: { box: [0, 0, 1, 1], pair: ["ref", "tex"], ceiling: 2 }, changed: { box: [0, 0, 1, 1], pair: ["plain", "tex"], floor: 20 } };
  assert.equal(judgeClientPictures("t", { plain: grey, ref: magenta, tex: magenta }, boxes).failed, 0);
  assert.equal(judgeClientPictures("t", { plain: grey, ref: grey, tex: magenta }, boxes).failed, 1);
  const none = judgeClientPictures("t", { plain: grey, ref: null, tex: magenta }, boxes);
  assert.equal(none.failed, 1);
  assert.match(none.lines[0], /^FAIL t same: no capture/);
});

test("the material tables are read as sorted actor lines alone", () => {
  assert.deepEqual(materialLines("x\nfua_actormaterials: tid=4 zxtex unused=0\r\nfua_actormaterials: tid=1 zxtex unused=0\n"),
    ["fua_actormaterials: tid=1 zxtex unused=0", "fua_actormaterials: tid=4 zxtex unused=0"]);
  assert.deepEqual(materialLines(undefined), []);
});
