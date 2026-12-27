import { test } from "node:test";
import assert from "node:assert/strict";
import { buildClosetsMap, buildClosetsWad, cvarOf } from "../scenarios/chaseclosets.mjs";
import { CLOSETS, COUNTERS, COUNT_AFTER_TICS, DEPTH, FRONT, RADIUS, SIDES, SIZE } from "../scenarios/smartchasecrowds.mjs";
import { parseUdmf } from "../src/udmf.mjs";

const DOOR = 96;

test("nobody starts inside another or a wall", () => {
  FRONT.forEach(([t, x, y], i) => {
    assert.ok(x >= RADIUS[t] && x <= DEPTH - RADIUS[t] && Math.abs(y) <= SIZE / 2 - RADIUS[t], `${i}`);
    for (const [u, ux, uy] of FRONT.slice(0, i)) assert.ok(Math.max(Math.abs(x - ux), Math.abs(y - uy)) >= RADIUS[t] + RADIUS[u], `${i}`);
  });
});

test("nobody fits through the doorway from where it stands, two share it, and there is room for one to make way", () => {
  for (const [t, , y] of FRONT) assert.ok(Math.abs(y) + RADIUS[t] > DOOR);
  assert.equal(FRONT.filter(([t, , y]) => Math.abs(y) - RADIUS[t] < DOOR).length, 2);
  assert.ok(FRONT.reduce((sum, [t]) => sum + 2 * RADIUS[t], 0) <= SIZE);
});

test("the map holds every closet under one TID, the one counter counts them all, and the side turns the maps on for all", () => {
  const u = parseUdmf(buildClosetsMap(CLOSETS).textmap()), text = buildClosetsWad(CLOSETS, COUNT_AFTER_TICS).toString("latin1");
  assert.equal(u.thing.filter((t) => t.id === CLOSETS[0].tid).length, CLOSETS.length * FRONT.length);
  for (const closet of CLOSETS) assert.match(text, new RegExp(`server int ${cvarOf(closet)} = -1;`));
  assert.deepEqual(COUNTERS.map((c) => c.command), [cvarOf(CLOSETS[0])]);
  assert.equal(SIDES[0].launchCvars.sv_fua_smartchase, 2);
});
