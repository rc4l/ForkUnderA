import { test } from "node:test";
import assert from "node:assert/strict";
import { MIDS, STEPS, BOXES, VANTAGES, SIDES, buildMap, buildUdmfPartLightWad } from "../scenarios/udmfpartlight.mjs";
import { readWad } from "../src/udmf.mjs";
import { SPECIAL } from "../src/doomnums.mjs";

test("the map carries every middle's and step's part light keys, relative and absolute", () => {
  const text = buildMap().textmap();
  for (const keys of [...MIDS, ...STEPS]) for (const [k, v] of Object.entries(keys)) assert.match(text, new RegExp(`${k} = ${v}`));
  for (const part of ["top", "mid", "bottom"]) assert.match(text, new RegExp(`lightabsolute_${part} = true`));
});

test("the 3D floor's block has a control sector whose line sets it, and its face's wall carries an upper and a middle light", () => {
  const m = buildMap();
  const setter = m.lines.find((l) => l.special === SPECIAL.Sector_Set3DFloor);
  assert.ok(setter, "a line sets the 3D floor");
  const target = m.sectors.findIndex((s) => s.id === setter.arg0);
  assert.ok(target >= 0, "the 3D floor's block is tagged");
  assert.ok(m.sides.some((s) => s.light_top === 80 && s.light_mid === -80 && s.sector !== target), "the face's wall faces the room");
});

test("MAP02's script 2 brightens the rooms and MAP01's does nothing, and both sides run it", () => {
  const lumps = readWad(buildUdmfPartLightWad());
  const names = lumps.map((l) => l.name);
  assert.deepEqual(names.filter((n) => /^MAP/.test(n)), ["MAP01", "MAP02"]);
  const behaviors = lumps.filter((l) => l.name === "BEHAVIOR");
  assert.equal(behaviors.length, 2);
  assert.ok(behaviors[1].data.length > behaviors[0].data.length, "MAP02's script does more");
  for (const side of SIDES) assert.deepEqual(side.commands, ["puke 2"]);
});

test("every box names a vantage and is ordered, on both maps", () => {
  const vantages = new Set(VANTAGES.map((v) => v.name));
  for (const map of ["MAP01", "MAP02"]) {
    assert.equal(Object.keys(BOXES[map]).length, MIDS.length + 2 * STEPS.length + 1);
    for (const [name, b] of Object.entries(BOXES[map])) {
      assert.ok(vantages.has(b.vantage), `${map} ${name} names ${b.vantage}`);
      assert.ok(b.box[0] < b.box[2] && b.box[1] < b.box[3], `${map} ${name}'s box is ordered`);
    }
  }
});
