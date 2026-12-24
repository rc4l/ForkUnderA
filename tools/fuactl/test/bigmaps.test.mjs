import { test } from "node:test";
import assert from "node:assert/strict";
import { buildFarMap, buildSnakeMap, judgeRefusal, FAR_X } from "../scenarios/bigmaps.mjs";

const TINY = { cells: 3, rows: 4, size: 32, gap: 32 };

// [Doruk-Aksoy] Sectors reached from sector 0 over two-sided lines, keeping each path's length, as a recursive walk would go one frame deeper per step.
function walk(m, { stopAtZoneBoundary = false } = {}) {
  const links = m.sectors.map(() => []);
  for (const l of m.lines) {
    if (!l.twosided || (stopAtZoneBoundary && l.zoneboundary)) continue;
    const a = m.sides[l.sidefront].sector, b = m.sides[l.sideback].sector;
    links[a].push(b);
    links[b].push(a);
  }
  const depth = new Map([[0, 1]]);
  const queue = [0];
  while (queue.length) {
    const s = queue.shift();
    for (const n of links[s]) if (!depth.has(n)) { depth.set(n, depth.get(s) + 1); queue.push(n); }
  }
  return { reached: depth.size, deepest: Math.max(...depth.values()), links };
}

test("the snake is one corridor: every sector reached, each the next one deeper", () => {
  const m = buildSnakeMap(TINY);
  const sectors = TINY.cells * TINY.rows + TINY.rows - 1;
  assert.equal(m.sectors.length, sectors);
  const { reached, deepest, links } = walk(m);
  assert.equal(reached, sectors);
  assert.equal(deepest, sectors);
  assert.ok(links.every((l) => l.length <= 2));
});

test("every sector of the snake is closed: each of its vertices starts one of its sides' lines and ends another", () => {
  const m = buildSnakeMap(TINY);
  const ends = m.sectors.map(() => new Map());
  const bump = (s, v, d) => ends[s].set(v, (ends[s].get(v) || 0) + d);
  for (const l of m.lines) {
    bump(m.sides[l.sidefront].sector, l.v1, 1);
    bump(m.sides[l.sidefront].sector, l.v2, -1);
    if (l.twosided) { bump(m.sides[l.sideback].sector, l.v2, 1); bump(m.sides[l.sideback].sector, l.v1, -1); }
  }
  for (const e of ends) assert.ok([...e.values()].every((d) => d === 0));
});

test("zone boundaries leave each sound zone a row while the map stays one region", () => {
  const m = buildSnakeMap(TINY, { zoneBoundaries: true });
  assert.equal(m.lines.filter((l) => l.zoneboundary).length, TINY.rows - 1);
  assert.equal(walk(m).reached, m.sectors.length);
  assert.equal(walk(m, { stopAtZoneBoundary: true }).reached, TINY.cells);
});

test("the far map has a vertex past what 16.16 holds", () => {
  assert.ok(buildFarMap().vertices.some((v) => v.x === FAR_X && FAR_X > 32767));
});

test("a refusal passes only with the error and outside MAP02", () => {
  const error = `Script error, "MAP02" line 29:\nvertex X = ${FAR_X} is outside the -32768 to 32767.99998 units a map coordinate can hold`;
  assert.deepEqual(judgeRefusal(error, { map: "MAP02", inlevel: false }), []);
  assert.deepEqual(judgeRefusal("", { map: "MAP02", inlevel: true }),
    [`no error named the vertex at x ${FAR_X} ()`, "MAP02 loaded with its far room wrapped round"]);
});
