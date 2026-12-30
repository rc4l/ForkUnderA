// [Kaori-Chani] netviewpoints' judging: how old a client's place for a monster is, and the faults.
import { test } from "node:test";
import assert from "node:assert/strict";
import { ageOf, bloodSeen, BACK, buildPk3, CULL, FEWEST, FRESH, groupFaults, groupStats, HALL,
  inBox, MAPS, lastTiers, quantile, SKY_STACK, SLOW, tierFaults,
} from "../scenarios/netviewpoints.mjs";

// [Kaori-Chani] A walker going 4 units a tic, its frame changing every 8.
const at = (tic) => ({ c: "ZxWalker", netid: 7, x: 9000 + tic * 4, y: 100,
  sprite: `POSS${"ABCD"[(tic >> 3) & 3]}` });
const history = Array.from({ length: 300 }, (_, tic) => ({ tic, actors: [at(tic)] }));
const byTic = new Map(history.map((h) => [h.tic, new Map(h.actors.map((a) => [a.netid, a]))]));
const group = { name: "a room", at: { x0: 8000, y0: 0, x1: 12000, y1: 512 }, shown: true };
const lagging = (lag) => Array.from({ length: 60 }, (_, i) =>
  ({ tic: 150 + i, actors: [at(150 + i - lag)] }));

test("a place is as old as the newest tic the server had it", () => {
  // [Kaori-Chani] Three tics back is as near as 12 units, so an age reads that much younger.
  assert.deepEqual(ageOf(byTic, 200, at(200)), { age: 0, frame: true });
  assert.equal(ageOf(byTic, 200, at(160)).age, 37);
  assert.equal(ageOf(byTic, 200, { ...at(200), x: 0 }).age, BACK);
  assert.equal(ageOf(byTic, 200, { ...at(200), sprite: at(203).sprite }).frame, true);
  assert.equal(ageOf(byTic, 200, { ...at(200), sprite: "POSSH" }).frame, false);
});

test("one that stands still, or is new, isn't judged", () => {
  const still = new Map([...byTic.keys()].map((t) => [t, new Map([[7, at(0)]])]));
  assert.equal(ageOf(still, 200, at(0)), null);
  assert.equal(ageOf(byTic, 50, at(50)), null);
  assert.equal(ageOf(byTic, 200, { ...at(200), netid: 8 }), null);
});

test("a shown group must be fresh and one nothing shows must not", () => {
  const fresh = groupStats(group, history, lagging(2));
  const old = groupStats(group, history, lagging(50));
  assert.equal(fresh.count, 60);
  assert.ok(fresh.most <= FRESH && old.most > SLOW);
  assert.deepEqual(groupFaults(group, fresh), []);
  assert.match(groupFaults(group, old)[0], /tics old at the half/);
  assert.deepEqual(groupFaults({ ...group, shown: false }, old), []);
  assert.match(groupFaults({ ...group, shown: false }, fresh)[0], /as if something showed it/);
  assert.match(groupFaults(group, { ...fresh, count: FEWEST - 1 })[0], /wasn't judged/);
  assert.match(groupFaults(group, { ...fresh, frames: 0.5 })[0], /50% of the time/);
});

test("blood counts only in the fight's room", () => {
  const blood = (x) => ({ actors: [{ c: "Blood", x, y: 100 }] });
  assert.equal(bloodSeen([blood(9000), blood(100), { actors: [at(1)] }], group.at), 1);
});

test("the last report's tiers, where any far work is a fault", () => {
  const line = (near, mid, far) =>
    `[snap] ghostframe: 97 mirrors | near ${near} (max 97) mid ${mid} far ${far} | relink`;
  assert.equal(lastTiers("nothing"), null);
  assert.deepEqual(lastTiers(`${line(91, 0, 6)}\n${line(97, 0, 0)}\n`),
    { near: 97, mid: 0, far: 0 });
  assert.deepEqual(tierFaults({ near: 97, mid: 0, far: 0 }), []);
  assert.match(tierFaults({ near: 91, mid: 0, far: 6 })[0], /^6 mirrors do a far one's work/);
  assert.equal(tierFaults(null).length, 1);
});

test("quantiles, and none of nothing", () => {
  assert.equal(quantile([3, 1, 2], 0.5), 2);
  assert.equal(quantile([3, 1, 2], 1), 3);
  assert.ok(Number.isNaN(quantile([], 0.5)));
});

test("the skybox's hall is behind its view, past its near ring and in a mirror's cull", () => {
  assert.ok(HALL.view - HALL.pen > 1024);
  assert.ok(HALL.length + (HALL.length - HALL.view) < CULL);
  assert.ok(HALL.x - 1024 > CULL);
});

test("the room above a skybox's is past the cull from it and from the player", () => {
  assert.ok(SKY_STACK.high - SKY_STACK.low - 512 > CULL);
  assert.ok(SKY_STACK.high - 1024 > CULL);
});

test("every map builds, its groups apart", () => {
  assert.ok(buildPk3().length > 1000);
  for (const { groups } of Object.values(MAPS))
    groups.forEach((g, i) => groups.slice(i + 1).forEach((o) =>
      assert.ok(!inBox(g.at, { x: (o.at.x0 + o.at.x1) / 2, y: (o.at.y0 + o.at.y1) / 2 }))));
});
