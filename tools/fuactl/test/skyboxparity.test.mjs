import test from "node:test";
import assert from "node:assert/strict";
import { MAPS, VIEWS, TOLERANCE, BLOCK_TOLERANCE, buildSkyboxPk3, judgeViews, meanDifference, skyMap, viewScript, worstBlock } from "../uzdoom/skyboxparity.mjs";

test("judgeViews names each view past either tolerance or of another size", () => {
  assert.deepEqual(judgeViews("SKY01", [{ mean: 0, block: 0 }, { mean: 1.8, block: 6 }, { mean: TOLERANCE, block: BLOCK_TOLERANCE }]), []);
  assert.deepEqual(judgeViews("SKT01", [{ mean: 0.4, block: 5 }, { mean: 46.5, block: 200 }, { mean: NaN, block: NaN }, { mean: 1.8, block: 117 }]),
    ["SKT01 view 1 differs by 46.5", "SKT01 view 2 differs by a picture size", "SKT01 view 3 has a block differing by 117"]);
});

test("worstBlock finds a small wrong square the whole picture's mean hides", () => {
  const w = 64, h = 64, a = { w, h, channels: 3, data: Buffer.alloc(w * h * 3) }, b = { w, h, channels: 3, data: Buffer.alloc(w * h * 3) };
  for (let y = 32; y < 64; y++) for (let x = 32; x < 64; x++) b.data.fill(120, (y * w + x) * 3, (y * w + x) * 3 + 3);
  assert.equal(worstBlock(a, b), 120);
  assert.equal(meanDifference(a, b), 30);
  assert.equal(worstBlock(a, a), 0);
});

test("meanDifference averages every colour channel and refuses pictures of two sizes", () => {
  const a = { w: 2, h: 1, channels: 3, data: Buffer.from([0, 0, 0, 10, 10, 10]) };
  const b = { w: 2, h: 1, channels: 4, data: Buffer.from([3, 3, 3, 255, 10, 10, 10, 255]) };
  assert.equal(meanDifference(a, b), 1.5);
  assert.ok(Number.isNaN(meanDifference(a, { ...b, w: 1 })));
});

test("each box is the level's sky on one map and a transfer line's on another", () => {
  assert.deepEqual(MAPS.filter((m) => m.transfer).map((m) => m.sky), MAPS.filter((m) => !m.transfer).map((m) => m.sky));
  // [rc4l] The transfer room tags itself and its north line gives it the box, as Eviternity II's 271 lines do.
  const room = skyMap(true, "ZXBOX6");
  assert.equal(room.sectors[0].id, 5);
  assert.deepEqual(room.lines.filter((l) => l.special).map((l) => [l.special, l.arg0, l.arg1, l.arg2]), [[190, 5, 255, 0]]);
  assert.equal(room.sides.filter((s) => s.texturetop).map((s) => s.texturetop).join(), "ZXBOX6");
  assert.equal(skyMap(false, "ZXBOX6").lines.filter((l) => l.special).length, 0);
});

test("the script turns through every view and the pk3 holds the boxes and their faces", () => {
  assert.match(viewScript(), new RegExp(`i < ${VIEWS.length}`));
  const text = buildSkyboxPk3(Buffer.from("ACS")).toString("latin1");
  for (const name of ["maps/SKY01.wad", "maps/SKT03.wad", "textures/ZXFWRAP.png", "Skybox ZXBOXF fliptop", "Skybox ZXBOX3 { ZXFWRAP ZXFT ZXFB }"]) assert.ok(text.includes(name), name);
});
