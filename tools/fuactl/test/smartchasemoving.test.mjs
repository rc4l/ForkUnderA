import { test } from "node:test";
import assert from "node:assert/strict";
import { buildMovingMap, buildMovingWad, cvarOf, moverOf, polyOf, tagOf, COUNTERS, LANES, ROOM_TAG } from "../scenarios/smartchasemoving.mjs";
import { ENGINE_THING, SPECIAL } from "../src/doomnums.mjs";
import { parseUdmf } from "../src/udmf.mjs";

const u = parseUdmf(buildMovingMap().textmap());

test("every slab's model is one sector that names the sector it hangs in", () => {
  const models = u.linedef.filter((l) => l.special === SPECIAL.Sector_Set3DFloor);
  assert.deepEqual(models.map((l) => l.arg0).sort(), LANES.flatMap((lane, k) => Object.keys(lane.slabs || {}).map((n) => tagOf(k, n))).sort());
  LANES.forEach((lane, k) => Object.keys(lane.slabs || {}).forEach((n) => {
    assert.equal(u.sector.filter((s) => s.id === moverOf(k, n)).length, 1);
    assert.equal(u.sector.filter((s) => s.id === tagOf(k, n)).length, 1);
  }));
});

test("every polyobject has its start line, its anchor and its place", () => {
  const polys = LANES.flatMap((lane, k) => (lane.polys || []).map((_, i) => polyOf(k, i)));
  assert.ok(polys.length > 0);
  for (const p of polys) {
    assert.equal(u.linedef.filter((l) => l.special === SPECIAL.Polyobj_StartLine && l.arg0 === p).length, 1);
    for (const type of [ENGINE_THING.PolyAnchor, ENGINE_THING.PolySpawn]) assert.equal(u.thing.filter((t) => t.type === type && t.angle === p).length, 1);
  }
});

test("the map is closed, no walker shares a tid or a spot, and only the room carries its tag", () => {
  const ends = new Map();
  for (const l of u.linedef) for (const v of [l.v1, l.v2]) ends.set(v, (ends.get(v) || 0) + 1);
  assert.deepEqual([...ends.values()].filter((n) => n < 2), []);
  const walkers = u.thing.filter((t) => t.id);
  assert.equal(new Set(walkers.map((t) => t.id)).size, walkers.length);
  assert.equal(new Set(walkers.map((t) => `${t.x},${t.y}`)).size, walkers.length);
  assert.equal(u.sector.filter((s) => s.id === ROOM_TAG).length, 1);
});

test("each lane has a counter that reads -1 until the count", () => {
  const text = buildMovingWad().toString("latin1");
  for (const lane of LANES) assert.match(text, new RegExp(`server int ${cvarOf(lane)} = -1;`));
  assert.deepEqual(COUNTERS.map((c) => c.command), LANES.map(cvarOf));
});
