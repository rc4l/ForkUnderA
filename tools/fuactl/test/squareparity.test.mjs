import test from "node:test";
import assert from "node:assert/strict";
import { ACTORS, buildSquarePk3, judgeSquares } from "../uzdoom/squareparity.mjs";

test("judgeSquares names a sprite whose quarters, width or height differ from UZDoom's", () => {
  const uz = ACTORS.slice(1).map(() => ({ quarters: "RGBY", w: 1.095, h: 0.913 }));
  assert.deepEqual(judgeSquares(uz, uz), []);
  const ours = uz.map((s) => ({ ...s }));
  ours[0] = { quarters: "RGBY", w: 1, h: 0.913 };
  ours[4] = { quarters: "BRYG", w: 1.095, h: 1 };
  assert.deepEqual(judgeSquares(uz, ours),
    [`${ACTORS[1].cls} w 1.000, UZDoom 1.095`, `${ACTORS[5].cls} reads BRYG, UZDoom RGBY`, `${ACTORS[5].cls} h 1.000, UZDoom 0.913`]);
});

test("the pk3 squares, stretches and rolls the sprite", () => {
  const text = buildSquarePk3().toString("latin1");
  for (const name of ["maps/MAP01.wad", "sprites/ZXQDA0.png", "+SQUAREPIXELS", "+STRETCHPIXELS", "+ROLLSPRITE", "A_SetRoll(90)"]) assert.ok(text.includes(name), name);
});
