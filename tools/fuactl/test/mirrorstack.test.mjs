// [Doruk-Aksoy] mirrorstack's maps, without an engine.
import { test } from "node:test";
import assert from "node:assert/strict";
import { buildMirrorStackMap, CASES, VANTAGES, BOXES, DX, SIZE, LEDGE, LEVEL_HEIGHT } from "../scenarios/mirrorstack.mjs";
import { SPECIAL, THING } from "../src/doomnums.mjs";

const anchors = (m, type) => new Map(m.things.filter((t) => t.type === type).map((t) => [t.id, t]));
const mirrors = (m) => m.lines.filter((l) => l.special === SPECIAL.Line_Mirror);
const ends = (m, l) => [m.vertices[l.v1], m.vertices[l.v2]];

test("every map has the mirrors its case names, all in the player's room", () => {
  for (const [map, c] of Object.entries(CASES)) {
    const m = buildMirrorStackMap(c), found = mirrors(m);
    assert.equal(found.length, c.facing ? 2 : 1, map);
    for (const l of found) for (const v of ends(m, l)) assert.ok(v.x >= 0 && v.x <= SIZE && v.y >= 0 && v.y <= SIZE, map);
  }
});

test("only the cut room's mirror slants", () => {
  for (const [map, c] of Object.entries(CASES)) {
    const m = buildMirrorStackMap(c), [a, b] = ends(m, mirrors(m)[0]);
    assert.equal(a.x !== b.x && a.y !== b.y, !!c.cut, map);
  }
});

test("each stacked room is an anchor pair away from the one it opens off, the lower anchor in the lower room", () => {
  for (const [map, c] of Object.entries(CASES)) {
    if (c.sky) continue;
    const m = buildMirrorStackMap(c), lower = anchors(m, THING.LowerStackLookOnly), upper = anchors(m, THING.UpperStackLookOnly);
    assert.equal(lower.size, c.levels ?? 1, map);
    for (const [tid, low] of lower) {
      assert.equal(upper.get(tid).x - low.x, c.below ? -DX : DX, map);
      assert.equal(upper.get(tid).y, low.y, map);
    }
  }
});

test("a stacked room meets the plane it is seen through", () => {
  const rooms = buildMirrorStackMap(CASES.MAP03).sectors;
  for (let i = 1; i < rooms.length; i++) assert.equal(rooms[i].heightfloor, rooms[i - 1].heightceiling);
  const [, pit, under] = buildMirrorStackMap(CASES.MAP02).sectors;
  assert.equal(under.heightfloor + LEVEL_HEIGHT, pit.heightfloor);
});

test("each map is judged from inside the player's room, off the pit's edge where there is one", () => {
  const at = Object.fromEntries(VANTAGES.map((v) => [v.name, v.at]));
  for (const [map, { below }] of Object.entries(CASES))
    for (const { vantage } of Object.values(BOXES[map])) assert.equal(at[vantage].y < LEDGE && at[vantage].z === LEVEL_HEIGHT, !!below, map);
});
