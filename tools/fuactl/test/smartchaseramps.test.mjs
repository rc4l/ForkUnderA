import { test } from "node:test";
import assert from "node:assert/strict";
import { buildRampsMap, buildRampsWad, cvarOf, COUNTERS, LANES, ROOM_TAG } from "../scenarios/smartchaseramps.mjs";
import { parseUdmf } from "../src/udmf.mjs";

const u = parseUdmf(buildRampsMap().textmap());
const heightAt = (s, x) => -(s.floorplane_d + s.floorplane_a * x) / s.floorplane_c;
const widest = 48, narrowest = 30, step = 24;

test("each lane has a ramp neither walker gets up and one both do, from the lane's floor to the room's", () => {
  const ramps = u.sector.map((s, i) => ({ s, i })).filter(({ s }) => s.floorplane_c !== undefined);
  assert.equal(ramps.length, 2 * LANES.length);
  LANES.forEach(({ drop }, k) => {
    const steps = ramps.slice(2 * k, 2 * k + 2).map(({ s, i }) => {
      const xs = u.linedef.filter((l) => [l.sidefront, l.sideback].some((d) => d !== undefined && u.sidedef[d].sector === i)).flatMap((l) => [u.vertex[l.v1].x, u.vertex[l.v2].x]);
      assert.ok(Math.abs(heightAt(s, Math.min(...xs))) < 0.01);
      assert.ok(Math.abs(heightAt(s, Math.max(...xs)) + drop) < 0.01);
      return s.floorplane_a / s.floorplane_c;
    });
    assert.ok(steps[0] * narrowest > step && steps[0] < 1);
    assert.ok(steps[1] * widest < step);
  });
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
  const text = buildRampsWad().toString("latin1");
  for (const lane of LANES) assert.match(text, new RegExp(`server int ${cvarOf(lane)} = -1;`));
  assert.deepEqual(COUNTERS.map((c) => c.command), LANES.map(cvarOf));
});
