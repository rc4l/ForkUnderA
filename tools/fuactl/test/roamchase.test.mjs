import { test } from "node:test";
import assert from "node:assert/strict";
import { arrival, BLOCK, buildMap, buildWad, EVERY, judgeLaunch, judgeSamples, KINDS, PLAYER, sees, side, spread, STARTS, strayAfterSight, TICS, walked } from "../scenarios/roamchase.mjs";
import { parseUdmf } from "../src/udmf.mjs";

const COUNT = TICS / EVERY, STEP = 4 * EVERY, SOUTH = BLOCK.y0 - 60, NORTH = BLOCK.y1 + 60;
// [Doruk-Aksoy] A walk over these points at the scenario's pace, one row a sample, standing at the end.
function walk(points) {
  const rows = [];
  let [x, y] = points[0], k = 1;
  for (let i = 0; i < COUNT; i++) {
    rows.push({ x, y, facing: 0, from: 0, to: 0, frame: 0 });
    for (let left = STEP; left > 0 && k < points.length;) {
      const [tx, ty] = points[k], d = Math.hypot(tx - x, ty - y), go = Math.min(left, d);
      if (d > 0) { x += ((tx - x) * go) / d; y += ((ty - y) * go) / d; }
      left -= go;
      if (go === d) k++;
    }
  }
  return rows;
}
const round = (start, y, via = [], end = PLAYER) => walk([start, ...via, [BLOCK.x0 - 60, y], [BLOCK.x1 + 60, y], end]);
const GOOD = {
  RmGood: (s) => round(s, SOUTH),
  RmCorner: (s) => round(s, SOUTH),
  RmWall: (s) => round(s, SOUTH, [[BLOCK.x0 - 30, 620]]),
  RmBad: (s, k) => round(s, SOUTH, [[200, 200], [200, k % 2 ? 1400 : 900]]),
  RmMixed: (s, k) => round(s, SOUTH, k % 2 ? [[300, 300]] : []),
  RmFlank: (s, k) => round(s, k % 2 ? SOUTH : NORTH),
};
function samples(change = {}) {
  const tracks = Object.fromEntries(KINDS.flatMap(({ name, starts = STARTS }) => starts.map((s, k) => [`${name}#${k + 1}`, (change[name] ?? GOOD[name])(s, k)])));
  return Array.from({ length: COUNT }, (_, i) => Object.fromEntries(Object.entries(tracks).map(([k, t]) => [k, t[i]])));
}
const faults = (change) => judgeSamples(samples(change)).faults.join("; ");

test("every kind starts at every place before the block", () => {
  const u = parseUdmf(buildMap().textmap());
  for (const { name, num, props, starts = STARTS } of KINDS) {
    assert.deepEqual(u.thing.filter((t) => t.type === num).map((t) => [t.x, t.y]), starts);
    assert.ok(buildWad().toString("latin1").includes(`actor ${name} ${num}`) && buildWad().toString("latin1").includes(props));
  }
});

test("the block hides the player from the start and not from beside it", () => {
  for (const [x, y] of STARTS) assert.equal(sees({ x, y }), false);
  assert.equal(sees({ x: BLOCK.x1 + 10, y: SOUTH }), true);
  assert.equal(sees({ x: 100, y: PLAYER[1] }), false);
  assert.equal(sees({ x: PLAYER[0], y: 100 }), true);
});

test("a track's length, arrival, side and bearing", () => {
  const south = round(STARTS[0], SOUTH), north = round(STARTS[0], NORTH);
  assert.equal(side(south), "south");
  assert.equal(side(north), "north");
  assert.equal(side([{ x: 0, y: 0 }]), "none");
  assert.ok(walked(south) < walked(north) && arrival(south) > 0);
  assert.equal(arrival([{ x: 0, y: 0 }]), -1);
  assert.ok(spread([south, north], 500) > 30);
  assert.ok(strayAfterSight(south) < 1.05);
  assert.equal(strayAfterSight([{ x: 0, y: 760 }]), 1);
});

test("walks as promised pass", () => assert.equal(faults(), ""));

test("each promise broken is a fault", () => {
  assert.match(faults({ RmGood: GOOD.RmFlank }), /RmGood: 6 took the longer side/);
  assert.match(faults({ RmGood: GOOD.RmMixed }), /RmGood: walked/);
  assert.match(faults({ RmCorner: GOOD.RmFlank }), /RmCorner: 2 took the longer side/);
  assert.match(faults({ RmCorner: GOOD.RmWall }), /^RmCorner: walked along the block at [2-9]\.\d samples/);
  assert.match(faults({ RmWall: GOOD.RmCorner }), /RmWall: by the block at \d\.\d samples only/);
  assert.match(faults({ RmCorner: (s) => round(s, SOUTH, [[600, 700]]) }), /RmCorner: walked \d+ units on average, more than/);
  assert.match(faults({ RmBad: GOOD.RmGood }), /RmBad: walked .* hardly more.*RmMixed: walked .* not between/);
  assert.match(faults({ RmBad: () => walk([[200, 200]]) }), /RmBad: 12 of 12 never arrived/);
  assert.match(faults({ RmBad: (s) => round(s, SOUTH, [[200, 200], [200, 1400]], [2300, 200]).map((r) => r) }), /never arrived/);
  assert.match(faults({ RmMixed: (s) => walk([s, [BLOCK.x0 - 60, SOUTH], [BLOCK.x1 + 60, SOUTH], [2300, 1500], [2900, 1500], PLAYER]) }), /RmMixed: one still strayed with the player in sight/);
  assert.match(faults({ RmFlank: GOOD.RmGood }), /RmFlank: 0 of 12 took the longer side.*RmFlank: came in over/);
  assert.match(faults({ RmFlank: (s, k) => round(s, k % 2 ? SOUTH : NORTH, [[200, 200], [200, 1400]]) }), /RmFlank: walked/);
});

test("a walker not listed every time is a fault", () => {
  const all = samples();
  delete all[5]["RmGood#1"];
  assert.match(judgeSamples(all).faults.join(), /RmGood: 12 of 12 were listed every time/);
});

test("a launch steps to the wake and samples from there", async () => {
  const all = samples(), launch = (start) => {
    let now = start;
    return judgeLaunch({ rpc: async () => ({}) }, null, "vk", {}, { settle: async () => {}, step: async (_, n) => { now += n; },
      exec: async (_, cmd) => (cmd === "fua_copy_monsters" ? [`copied tic ${now}`, ...Object.entries(all[(now - 140) / EVERY] ?? {}).map(([k, r]) => { const [name, id] = k.split("#"); return `copied ${id} ${name} at ${r.x} ${r.y} 0 from 0 0 0 to 0 0 0 facing 0 from 0 to 0 frame 0`; })].join("\n") : "") });
  };
  assert.match((await launch(40)).line, /^PASS vk: RmGood/);
  assert.match((await launch(140)).line, /too late to watch/);
});
