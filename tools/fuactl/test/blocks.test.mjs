import test from "node:test";
import assert from "node:assert/strict";
import { PLAYER, blockSprite, blockDecorate, buildBlocksMap, buildBlocksPk3, shownBlocks, expectedBlocks } from "../uzdoom/blocks.mjs";
import * as distance from "../uzdoom/distancecheckparity.mjs";
import * as features from "../uzdoom/renderfeatureparity.mjs";

const near = { cls: "ZxA", num: 1, colour: "M", ahead: 100, x: 400, drawn: true, props: ['DistanceCheck "zx_far"'] };
const child = { cls: "ZxB", parent: "ZxA", num: 2, colour: "C", ahead: 200, x: 500, drawn: false };

test("a block's actor carries its own lines, and a child only its sprite over its parent's", () => {
  assert.equal(blockSprite(near), "ZXBM");
  const own = blockDecorate(near);
  assert.match(own, /^actor ZxA 1\n\{\n\tRadius 16\n\tHeight 64\n\t\+NOGRAVITY\n\t\+NOINTERACTION\n\tDistanceCheck "zx_far"\n/);
  assert.match(own, /\t\tZXBM A -1\n/);
  const derived = blockDecorate(child);
  assert.match(derived, /^actor ZxB : ZxA 2\n\{\n\tStates\n/);
  assert.match(derived, /\t\tZXBC A -1\n/);
});

test("the blocks stand north of the player facing it, and each colour's sprite is packed once", () => {
  const things = buildBlocksMap([near, child]).things;
  assert.deepEqual(things.map((t) => [t.type, t.x, t.y]), [[1, 400, PLAYER.y + 100], [2, 500, PLAYER.y + 200], [1, PLAYER.x, PLAYER.y]]);
  const text = buildBlocksPk3([near, child, { ...child, cls: "ZxC", num: 3 }], [{ name: "cvarinfo.txt", data: "x" }]).toString("latin1");
  for (const name of ["maps/MAP01.wad", "decorate.txt", "sprites/ZXBMA0.png", "sprites/ZXBCA0.png", "textures/ZXGRAY.png", "cvarinfo.txt"]) assert.ok(text.includes(name), name);
  const times = (name) => text.split(name).length - 1;
  assert.equal(times("sprites/ZXBCA0.png"), times("sprites/ZXBMA0.png"));
});

test("a picture's blocks are the colours with enough pixels, each once, and what must show is the drawn blocks' colours", () => {
  const M = [200, 0, 200], C = [0, 200, 200], G = [128, 128, 128];
  const img = { w: 3, h: 1, channels: 3, colorType: 2, data: Buffer.from([M, C, G].flat()) };
  assert.equal(shownBlocks(img, [near, child], 1), "MC");
  assert.equal(shownBlocks(img, [near, child], 2), "");
  assert.equal(expectedBlocks([near, child, { ...child, cls: "ZxC" }]), "M");
  assert.throws(() => expectedBlocks([near, { ...child, colour: "M" }]), /shares its colour/);
});

test("DistanceCheck's map: an inheriting far block hidden past the CVARINFO int, the others drawn", () => {
  assert.equal(distance.CVARINFO, "user int zx_drawfar = 512;\n");
  assert.equal(expectedBlocks(distance.BLOCKS), "MB");
  const [n, far, plain] = distance.BLOCKS;
  assert.deepEqual(n.props, ['DistanceCheck "zx_drawfar"']);
  assert.ok(n.ahead < 512 && far.ahead > 512 && plain.ahead > 512);
  assert.equal(far.parent, n.cls);
  assert.equal(plain.props, undefined);
});

test("the render feature map's blocks name UZDoom's RFF_ bits as numbers, as UZDoom's DECORATE must", () => {
  assert.equal(expectedBlocks(features.BLOCKS), "MB");
  const props = features.BLOCKS.flatMap((b) => b.props || []);
  assert.deepEqual(props, ["RenderRequired 3072", "RenderRequired 512", "RenderHidden 2048", "RenderHidden 512"]);
  assert.ok(props.every((p) => !/RFF_/.test(p)));
  assert.ok(features.BLOCKS.some((b) => b.parent && !b.drawn));
});
