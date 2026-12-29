import test from "node:test";
import assert from "node:assert/strict";
import { readWad } from "../src/udmf.mjs";
import { MAPS, SIZE, SWITCH_SHARE, SWITCHES_MOVED, LEAST_DRAWS, SWITCHES_BETWEEN, steadyRandom, buildWallOrderLoadWad, judgeLoad, grates } from "../scenarios/wallorderload.mjs";

test("the load wad holds every map", () => {
  const names = readWad(buildWallOrderLoadWad()).map((l) => l.name);
  for (const name of Object.keys(MAPS)) assert.ok(names.includes(name), name);
});

test("the crowded maps are the same every time and stay in the hall", () => {
  const text = grates().textmap();
  assert.equal(text, grates().textmap());
  for (const [, v] of text.matchAll(/\b[xy] = (-?[\d.]+);/g)) assert.ok(Number(v) >= 0 && Number(v) <= SIZE, v);
  const random = steadyRandom();
  for (let i = 0; i < 100; i++) { const r = random(); assert.ok(r > 0 && r < 1); }
});

test("a view passes with about as many switches and fails with many more, too few draws or no counters", () => {
  const ok = { off: 300, on: 310, draws: LEAST_DRAWS, ms: 0.1 };
  assert.equal(judgeLoad("x", ok).failed, 0);
  assert.match(judgeLoad("x", { ...ok, on: 300 * SWITCH_SHARE + SWITCHES_MOVED + 1 }).line, /^FAIL x: .* against 300 by distance alone/);
  assert.match(judgeLoad("x", { ...ok, draws: LEAST_DRAWS - 1 }).line, new RegExp(`only ${LEAST_DRAWS - 1} draws ordered`));
  assert.equal(judgeLoad("x", { ...ok, pieces: 400 }, 400).failed, 0);
  assert.match(judgeLoad("x", { ...ok, pieces: 399 }, 400).line, /only 399 pieces of sprites cut/);
  assert.match(judgeLoad("x", { ...ok, pieces: null }, 400).line, /only 0 pieces of sprites cut/);
  const portals = { ...ok, on: 300 * SWITCH_SHARE + SWITCHES_MOVED + SWITCHES_BETWEEN.MAP06 };
  assert.equal(judgeLoad("x", portals, 0, SWITCHES_BETWEEN.MAP06).failed, 0);
  assert.equal(judgeLoad("x", { ...portals, on: portals.on + 1 }, 0, SWITCHES_BETWEEN.MAP06).failed, 1);
  for (const gone of ["off", "on", "draws"]) assert.match(judgeLoad("x", { ...ok, [gone]: null }).line, /printed no switches/);
});
