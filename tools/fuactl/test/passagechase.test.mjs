import { test } from "node:test";
import assert from "node:assert/strict";
import { buildMap, CASES, DECORATE, FAR, judgeRooms, KINDS, passedOf, ROOM } from "../scenarios/passagechase.mjs";
import { parseUdmf } from "../src/udmf.mjs";

const standing = (goers, others) => KINDS.flatMap((k) => Array.from({ length: k.count }, () => ({ c: k.name, x: k.goes ? goers : others, y: 500 })));
const FOLLOWERS = KINDS.filter((k) => k.goes).reduce((n, k) => n + k.count, 0);

test("followers must come over by the mouths and the plain chase's must stay", () => {
  const good = standing(FAR + 300, 300);
  assert.match(judgeRooms("a", CASES[0], good, FOLLOWERS).line, /^PASS a open floor: PgWalk 6 of 6/);
  assert.match(judgeRooms("a", CASES[0], standing(300, 300), 0).line, /^FAIL .*6 PgWalk did not come over; .*0 went through the mouths/);
  assert.match(judgeRooms("a", CASES[0], standing(FAR + 300, FAR + 300), FOLLOWERS).line, /^FAIL .*4 PgPlain came over/);
  assert.match(judgeRooms("a", CASES[3], standing(FAR + 300, FAR + 300), FOLLOWERS).line, /^PASS/);
  assert.match(judgeRooms("a", CASES[3], good, 3).line, /^FAIL .*3 went through the mouths/);
  assert.match(judgeRooms("a", CASES[0], good.slice(1), FOLLOWERS).line, /^FAIL .*5 of 6 PgWalk live/);
  assert.match(judgeRooms("a", CASES[0], [{ ...good[0], x: ROOM + 90 }, ...good.slice(1)], FOLLOWERS).line, /1 PgWalk stand outside the rooms/);
  assert.equal(judgeRooms("a", CASES[0], good, NaN).failed, 1);
});

test("the count is read from the stats", () => {
  assert.equal(passedOf("  mouths: 14 walkers went through; looked at 3 times"), 14);
  assert.ok(Number.isNaN(passedOf("")));
});

test("every kind stands in the first room, and only the second map has a way round", () => {
  for (const [round, sectors] of [[false, 3], [true, 4]]) {
    const map = parseUdmf(buildMap(round, 2).textmap());
    assert.equal(map.sector.length, sectors);
    for (const k of KINDS) assert.equal(map.thing.filter((t) => t.type === k.num && t.x < ROOM).length, k.count);
    assert.deepEqual(map.thing.filter((t) => t.type <= 4).map((t) => t.type), [1, 2]);
  }
  for (const k of KINDS) assert.match(DECORATE, new RegExp(`actor ${k.name} ${k.num}`));
});
