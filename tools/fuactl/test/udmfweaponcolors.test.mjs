import { test } from "node:test";
import assert from "node:assert/strict";
import { BAYS, BOXES, SIDES, VANTAGES, bayX, buildWeaponMap, buildUdmfWeaponColorsWad, weaponBoxes } from "../scenarios/udmfweaponcolors.mjs";
import { BOXES as MODEL_BOXES } from "../scenarios/udmfhudmodelcolors.mjs";
import { buildHudModelPk3 } from "../scenarios/hudmodel.mjs";
import { readWad } from "../src/udmf.mjs";

test("each bay's sector carries only its own sprite colour keys, the first none", () => {
  const m = buildWeaponMap();
  assert.equal(m.sectors.length, BAYS.length);
  assert.deepEqual(Object.keys(BAYS[0]), []);
  BAYS.forEach((keys, i) => {
    for (const [k, v] of Object.entries(keys)) assert.equal(m.sectors[i][k], v);
    for (const k of Object.keys(m.sectors[i])) if (k.startsWith("color")) assert.ok(k in keys, `bay ${i} has only its own ${k}`);
  });
  assert.match(m.textmap(), /color_sprites = 16736256/);
});

test("one start, in the first bay, and a vantage inside every bay", () => {
  const m = buildWeaponMap();
  const starts = m.things.filter((t) => t.type === 1);
  assert.equal(starts.length, 1);
  assert.ok(starts[0].x > bayX(0) && starts[0].x < bayX(0) + 256);
  VANTAGES.forEach((v, i) => assert.ok(v.at.x > bayX(i) && v.at.x < bayX(i) + 256, v.name));
});

test("every box is on its own bay's vantage, the sprite's ceiling 2 and the model's 1", () => {
  for (const [boxes, ceiling] of [[BOXES, 2], [MODEL_BOXES, 1]]) {
    const names = Object.keys(boxes.MAP01);
    assert.equal(names.length, BAYS.length);
    names.forEach((n, i) => {
      assert.equal(boxes.MAP01[n].vantage, `bay${i}`);
      assert.equal(boxes.MAP01[n].ceiling, ceiling);
    });
  }
  assert.deepEqual(weaponBoxes([0, 0, 1, 1], 3).MAP01.weapon1, { vantage: "bay1", box: [0, 0, 1, 1], ceiling: 3 });
});

test("both sides show the weapon the harness hides", () => {
  assert.ok(SIDES.length >= 2);
  for (const s of SIDES) assert.deepEqual(s.commands, ["r_drawplayersprites 1"]);
});

test("the wad holds MAP01, and the HUD model pk3 takes the bays' map in place of its room", () => {
  assert.deepEqual(readWad(buildUdmfWeaponColorsWad()).map((l) => l.name).slice(0, 2), ["MAP01", "TEXTMAP"]);
  const withBays = buildHudModelPk3({ map: buildWeaponMap() }), plain = buildHudModelPk3();
  assert.ok(withBays.includes(Buffer.from("color_sprites")));
  assert.ok(!plain.includes(Buffer.from("color_sprites")));
});
