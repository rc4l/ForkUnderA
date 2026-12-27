import { test } from "node:test";
import assert from "node:assert/strict";
import { buildLeavesMap, buildLeavesWad, closetTag, cvarOf, CLOSETS, COUNTED, COUNTERS, SIDES, TID } from "../scenarios/smartchaseleaves.mjs";
import { SPECIAL, THING } from "../src/doomnums.mjs";
import { parseUdmf } from "../src/udmf.mjs";

const map = parseUdmf(buildLeavesMap().textmap());

test("each closet has its own sector, monsters, landing spot and lines, which only monsters cross", () => {
  const lines = map.linedef.filter((l) => l.special === SPECIAL.Teleport);
  assert.equal(lines.length, CLOSETS.reduce((n, c) => n + c.lines.length, 0));
  for (const l of lines) assert.deepEqual([l.monstercross, l.repeatspecial, l.playercross], [true, true, undefined]);
  const landings = map.thing.filter((t) => t.type === THING.TeleportDest).map((t) => t.id);
  assert.equal(new Set(landings).size, CLOSETS.length);
  for (const l of lines) assert.ok(landings.includes(l.arg0));
  CLOSETS.forEach((c, k) => assert.equal(map.sector.filter((s) => s.id === closetTag(k)).length, 1, c.name));
});

test("a line teleports from its front alone, so each faces its closet's middle", () => {
  for (const l of map.linedef.filter((x) => x.special === SPECIAL.Teleport)) {
    const a = map.vertex[l.v1], b = map.vertex[l.v2], tagged = map.sector[map.sidedef[l.sidefront].sector].id;
    const k = tagged - closetTag(0), cx = 4096 + 256, cy = 768 * k + 384;
    assert.ok((b.x - a.x) * (cy - a.y) - (b.y - a.y) * (cx - a.x) < 0, CLOSETS[k].name);
  }
});

test("a turret, a statue and every closet has a counter that reads -1 until the count", () => {
  const text = buildLeavesWad().toString("latin1");
  assert.equal(COUNTERS.length, COUNTED.length);
  for (const name of COUNTED) assert.match(text, new RegExp(`server int ${cvarOf(name)} = -1;`));
  for (const tid of Object.values(TID)) assert.equal(map.thing.filter((t) => t.id === tid).length, 1);
  assert.match(text, /CHF_DONTMOVE/);
  assert.equal(SIDES[0].launchCvars.sv_fua_smartchase, 2);
});
