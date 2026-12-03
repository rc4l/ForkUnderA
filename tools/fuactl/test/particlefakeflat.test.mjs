import { test } from "node:test";
import assert from "node:assert/strict";
import { COUNTER, LAKES, SIDES, buildParticleFakeFlatWad } from "../scenarios/particlefakeflat.mjs";
import { SPECIAL } from "../src/doomnums.mjs";

test("each lake is a height transfer of its own, lit its own way, with the fountain in the near one", () => {
  const text = buildParticleFakeFlatWad().toString("latin1");
  for (const lake of LAKES) assert.match(text, new RegExp(`special\\s*=\\s*${SPECIAL.Transfer_Heights};[^}]*arg0\\s*=\\s*${lake.tag};`));
  assert.notEqual(LAKES[0].lightlevel, LAKES[1].lightlevel);
  assert.notEqual(LAKES[0].lightcolor, LAKES[1].lightcolor);
  assert.match(text, /type\s*=\s*9027;/);
});

test("the check runs beside GL and needs particles drawn and none differing", () => {
  assert.ok(SIDES[0].glBeside && SIDES[0].cvars.fua_sprite_check === 1 && SIDES[0].cvars.fua_dg_standalone === 1);
  assert.deepEqual(COUNTER.map((c) => [c.command, c.floor ?? null, c.ceiling ?? null]), [["fua_particles", 1, null], ["fua_sprite_report", null, 0]]);
});
