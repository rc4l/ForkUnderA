import { test } from "node:test";
import assert from "node:assert/strict";
import { buildWaysMap, buildWaysWad, cvarOf, walkersOf, BRIDGES, COUNTERS, LANDING_TAG, LAST_TAG, PIT, ROOMS, WALK } from "../scenarios/smartchaseways.mjs";
import { SPECIAL, THING } from "../src/doomnums.mjs";
import { parseUdmf } from "../src/udmf.mjs";

const u = parseUdmf(buildWaysMap().textmap());

test("the map is closed and only the last room carries its tag", () => {
  const ends = new Map();
  for (const l of u.linedef) for (const v of [l.v1, l.v2]) ends.set(v, (ends.get(v) || 0) + 1);
  assert.deepEqual([...ends.values()].filter((n) => n < 2), []);
  assert.equal(u.sector.filter((s) => s.id === LAST_TAG).length, 1);
});

test("every bridge hangs over a pit, its top level with the rooms, and touches the next", () => {
  const bridges = u.thing.filter((t) => t.type === 5061);
  assert.equal(bridges.length, BRIDGES.length);
  for (const b of bridges) {
    assert.equal(b.height + 8 + PIT, 0);
    assert.ok(ROOMS.every((r) => b.x < r.x[0] || b.x > r.x[1]), `${b.x}`);
  }
  for (let i = 1; i < BRIDGES.length; i++) if (BRIDGES[i][0] - BRIDGES[i - 1][0] < 512) assert.ok(Math.abs(BRIDGES[i][0] - BRIDGES[i - 1][0]) + Math.abs(BRIDGES[i][1] - BRIDGES[i - 1][1]) === 64 || i === 4);
});

test("one line teleports both players and monsters, from its front, which faces its room", () => {
  const lines = u.linedef.filter((l) => l.special === SPECIAL.Teleport);
  assert.equal(lines.length, 1);
  const [l] = lines, a = u.vertex[l.v1], b = u.vertex[l.v2], [x0, x1] = ROOMS[2].x;
  assert.deepEqual([l.playercross, l.monstercross, l.repeatspecial, l.arg0], [true, true, true, LANDING_TAG]);
  assert.ok((b.x - a.x) * (352 - a.y) - (b.y - a.y) * ((x0 + x1) / 2 - a.x) < 0);
  assert.equal(u.thing.filter((t) => t.type === THING.TeleportDest && t.id === LANDING_TAG).length, 1);
});

test("the walk ends in the last room, and every room before it has walkers of its own", () => {
  assert.ok(WALK.at(-1)[1] > ROOMS[3].x[0]);
  const all = [0, 1, 2].flatMap((r) => walkersOf(r).map((w) => ({ ...w, r })));
  assert.equal(new Set(all.map((w) => w.tid)).size, all.length);
  for (const w of all) assert.ok(w.x > ROOMS[w.r].x[0] + 64 && w.x < ROOMS[w.r].x[1] - 64 && w.y > 64 && w.y < 640);
});

test("each room but the last has a counter that reads -1 until the count", () => {
  const text = buildWaysWad().toString("latin1");
  for (const room of ROOMS.slice(0, 3)) assert.match(text, new RegExp(`server int ${cvarOf(room)} = -1;`));
  assert.deepEqual(COUNTERS.map((c) => c.command), ROOMS.slice(0, 3).map(cvarOf));
});
