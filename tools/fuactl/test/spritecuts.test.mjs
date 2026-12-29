import test from "node:test";
import assert from "node:assert/strict";
import { readWad } from "../src/udmf.mjs";
import { MAPS, VANTAGES, BOXES, CUTS, CUT_CEILING, buildSpriteCutsWad, pool, slant, paned, portal, LAYERS } from "../scenarios/spritecuts.mjs";

const PILLARS = /type = (30|48);/g;

test("the sprite cuts wad holds every map, each judged from every vantage", () => {
  const names = readWad(buildSpriteCutsWad()).map((l) => l.name);
  for (const map of MAPS) { assert.ok(names.includes(map), map); assert.equal(BOXES[map].view.ceiling, 1); }
});

test("each map's cut sprites are judged up close, each box in a view there is", () => {
  const views = new Set(VANTAGES.map((v) => v.name));
  for (const map of MAPS) {
    assert.ok(Object.keys(CUTS[map]).length >= 3, map);
    for (const [vantage, box] of Object.entries(CUTS[map])) {
      assert.ok(views.has(vantage), vantage);
      assert.deepEqual(BOXES[map][`${vantage}cut`], { box, block: 8, ceiling: CUT_CEILING[map], vantage });
      assert.ok(box[0] < box[2] && box[1] < box[3]);
    }
  }
});

test("the portal has all its layers with a sprite of each kind among them", () => {
  const text = portal().textmap();
  assert.equal(text.match(/alpha = 0\.08;/g).length, LAYERS);
  for (const style of ["translucent", "add"]) assert.match(text, new RegExp(`renderstyle = "${style}";`));
});

test("every map has pillars standing in its walls", () => {
  for (const build of [pool, slant, paned]) assert.ok(build().textmap().match(PILLARS).length >= 5);
});
