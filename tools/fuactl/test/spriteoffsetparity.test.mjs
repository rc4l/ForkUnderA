import test from "node:test";
import assert from "node:assert/strict";
import { ACTORS, OFFSET, buildSpriteOffsetPk3, judgeOffsets } from "../uzdoom/spriteoffsetparity.mjs";

test("judgeOffsets names an actor whose quarters or middle differ from UZDoom's", () => {
  const uz = ACTORS.map((_, i) => ({ quarters: "RGBY", x: 0.2 + i * 0.2, y: 0.4 }));
  assert.deepEqual(judgeOffsets(uz, uz), []);
  const ours = uz.map((s) => ({ ...s }));
  ours[1] = { ...ours[1], x: ours[1].x + 0.02 };
  ours[3] = { ...ours[3], quarters: "BYRG" };
  assert.deepEqual(judgeOffsets(uz, ours), [`${ACTORS[1].cls} sits at 0.420, 0.400, UZDoom 0.400, 0.400`, `${ACTORS[3].cls} reads BYRG, UZDoom RGBY`]);
});

test("the pk3 shifts three actors, two with an axis flipped, and leaves the first alone", () => {
  const text = buildSpriteOffsetPk3().toString("latin1");
  for (const name of ["maps/MAP01.wad", "sprites/ZXQDA0.png", "+FLIPSPRITEOFFSETX", "+FLIPSPRITEOFFSETY"]) assert.ok(text.includes(name), name);
  assert.equal(text.split(`A_SpriteOffset(${OFFSET.x}, ${OFFSET.y})`).length - 1, 3);
  assert.deepEqual(ACTORS.map((a) => a.shifted), [false, true, true, true]);
});
