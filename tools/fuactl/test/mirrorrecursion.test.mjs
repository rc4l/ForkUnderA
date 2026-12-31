import { test } from "node:test";
import assert from "node:assert/strict";
import { buildMirrorRecursionWad, BOXES, VANTAGES } from "../scenarios/mirrorrecursion.mjs";
import { readWad, parseUdmf } from "../src/udmf.mjs";

const maps = readWad(buildMirrorRecursionWad()).filter((l) => l.name === "TEXTMAP").map((l) => parseUdmf(l.data.toString("latin1")));

// [Doruk-Aksoy] MAP01's two mirrors face each other and MAP02's four stand round the player, on a floor that reflects nothing.
test("MAP01 has two mirrors and MAP02 four on a plain floor", () => {
  assert.deepEqual(maps.map((m) => m.linedef.filter((l) => l.special === 182).length), [2, 4]);
  assert.equal(maps[1].sector[0].floor_reflect, undefined);
});

// [Doruk-Aksoy] Every box is judged from the vantage that stands in its own map's room.
test("every box names its vantage, inside its map's room", () => {
  for (const [i, boxes] of Object.values(BOXES).entries()) {
    const xs = maps[i].vertex.map((v) => v.x), ys = maps[i].vertex.map((v) => v.y);
    for (const b of Object.values(boxes)) {
      const { x, y } = VANTAGES.find((v) => v.name === b.vantage).at;
      assert.ok(x > Math.min(...xs) && x < Math.max(...xs) && y > Math.min(...ys) && y < Math.max(...ys));
    }
  }
});
