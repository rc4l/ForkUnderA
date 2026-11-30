import test from "node:test";
import assert from "node:assert/strict";
import { ACTORS, buildRollPk3, judgeRolls } from "../uzdoom/rollparity.mjs";

test("judgeRolls names a rolled actor whose quarters or drop differ from UZDoom's", () => {
  const uz = [{ quarters: "GYRB", drop: 0.5 }, { quarters: "GYRB", drop: 0.04 }];
  assert.deepEqual(judgeRolls(uz, uz), []);
  assert.deepEqual(judgeRolls(uz, [{ quarters: "GYRB", drop: 0.02 }, { quarters: "RGBY", drop: 0.04 }]),
    [`${ACTORS[1].cls} drops 0.02, UZDoom 0.50`, `${ACTORS[2].cls} reads RGBY, UZDoom GYRB`]);
});

test("the pk3 rolls two actors, one about its middle", () => {
  const text = buildRollPk3().toString("latin1");
  for (const name of ["maps/MAP01.wad", "sprites/ZXQDA0.png", "+ROLLSPRITE", "+ROLLCENTER", "A_SetRoll(90)"]) assert.ok(text.includes(name), name);
});
