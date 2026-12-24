import test from "node:test";
import assert from "node:assert/strict";
import { PIT_TAG, SLAB_TAG, GRID, SLAB_LOW, SLAB_HIGH, SLAB_TOP, PAUSES, buildManyMovers3dWad, midTravel } from "../scenarios/manymovers3d.mjs";

test("the map holds GRID x GRID tagged pits and one control sector whose 3D slab stands in all of them", () => {
  const text = buildManyMovers3dWad().toString("latin1");
  assert.equal([...text.matchAll(new RegExp(`id = ${PIT_TAG};`, "g"))].length, GRID * GRID);
  assert.equal([...text.matchAll(new RegExp(`id = ${SLAB_TAG};`, "g"))].length, 1);
  assert.equal([...text.matchAll(/special = 160;/g)].length, 1);
  assert.equal([...text.matchAll(new RegExp(`arg0 = ${PIT_TAG};`, "g"))].length, 1);
  assert.ok(text.includes(`heightfloor = ${SLAB_LOW};`));
  assert.ok(text.includes(`heightceiling = ${SLAB_TOP};`));
  assert.ok(text.includes("REDWALL"));
});

test("mid-travel is above the room's floor and well below where the slab was baked", () => {
  assert.ok(midTravel(20));
  assert.ok(!midTravel(0));
  assert.ok(!midTravel(SLAB_HIGH));
  assert.ok(!midTravel(SLAB_LOW));
  assert.ok(!midTravel(null));
});

test("the frame is held with the slab's bottom mid-travel by its own rule", () => {
  assert.equal(PAUSES.length, 1);
  assert.ok(PAUSES[0].holds({ floor: 12 }));
  assert.ok(!PAUSES[0].holds({ floor: 32 }));
  assert.ok(!PAUSES[0].holds(null));
});
