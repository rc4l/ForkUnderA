import test from "node:test";
import assert from "node:assert/strict";
import { readWad } from "../src/udmf.mjs";
import { MAPS, VANTAGES, BOXES, buildPlaneCutsWad, statue, shelf, step } from "../scenarios/planecuts.mjs";

test("the plane cuts wad holds every map, each judged whole and where a sprite stands in the glass", () => {
  const names = readWad(buildPlaneCutsWad()).map((l) => l.name);
  const views = new Set(VANTAGES.map((v) => v.name));
  for (const map of MAPS) {
    assert.ok(names.includes(map), map);
    assert.equal(BOXES[map].view.ceiling, 1);
    const close = Object.entries(BOXES[map]).filter(([name]) => name !== "view");
    assert.equal(close.length, 1);
    assert.ok(views.has(close[0][1].vantage));
  }
});

test("the glass is see-through and its tops are of many heights", () => {
  const text = statue().textmap();
  assert.equal(text.match(/special = 160;/g).length, 9);
  assert.equal(text.match(/arg3 = 170;/g).length, 9);
  for (const top of [12, 24, 90]) assert.match(text, new RegExp(`heightceiling = ${top}(\\.0)?;`));
  assert.equal(shelf().textmap().match(/special = 160;/g).length, 1);
  assert.equal(step().textmap().match(/type = 18;/g).length, 1);
});
