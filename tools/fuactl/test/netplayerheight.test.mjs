// [Kaori-Chani] netplayerheight's map, stages and scripts, and the figures and faults of its reads.
import test from "node:test";
import assert from "node:assert/strict";
import { PCD } from "../src/acs.mjs";
import { STAGES, ROOM_X, WIDTH, LENGTH, STEPS, HALF_FLOOR, RISE, LIFTS, READ_TICS, CONFIGS,
  JITTER_MS, DROP, LEDGE, LEDGE_Y, LEAD_TICS, BRIDGE_NUM, BRIDGE_Y, BRIDGE_RISE, DECORATE,
  HALF_CEILING, HEIGHT,
  stageCode, stageScript, buildHeightMap, buildPlayerHeightPk3, drawnRow, placesOf, median, bends,
  heightFigures, heightFaults, stageFaults, figureText } from "../scenarios/netplayerheight.mjs";

const stage = (name) => STAGES.find((s) => s.name === name);
const run = (zs, floor = null, mirror = true) =>
  zs.map((z, i) => ({ tic: 100 + i, y: 0, z, floor, mirror }));
const long = (z, floor, mirror) => run(Array(READ_TICS).fill(z), floor, mirror);

test("the map builds, with each lift's sector, every step and the ledge", () => {
  const { map, lifts } = buildHeightMap();
  for (const [name, { tag, from }] of Object.entries(LIFTS)) {
    assert.equal(map.sectors[lifts[name]].id, tag);
    assert.equal(map.sectors[lifts[name]].heightfloor, from);
  }
  assert.equal(map.sectors.length, 8 + STEPS + 2 + 2);
  assert.ok(buildPlayerHeightPk3().length > 0);
});

test("the half floor and the slope lie where their stages say", () => {
  const { map } = buildHeightMap();
  const heightAt = (s, y) => -(s.floorplane_b * y + s.floorplane_d) / s.floorplane_c;
  const [half, slope, high, low] = map.sectors.filter((s) => "floorplane_c" in s);
  assert.equal(heightAt(half, 256), HALF_FLOOR);
  assert.ok(Math.abs(heightAt(slope, 301) + DROP - stage("slope stand").z) < 1e-9);
  assert.equal(stage("slope up").floor(100), 100 * RISE);
  assert.equal(heightAt(high, 0), stage("step off").z);
  assert.equal(heightAt(high, 0) - heightAt(low, 0), LEDGE);
  assert.ok(stage("step off").y < LEDGE_Y);
});

test("whoever hangs starts with their top on the ceiling or under it, and only they do", () => {
  const ceilingAt = (s, y) => -(s.ceilingplane_b * y + s.ceilingplane_d) / s.ceilingplane_c;
  const [half, slope] = buildHeightMap().map.sectors.filter((s) => "ceilingplane_c" in s);
  assert.equal(ceilingAt(half, 256), HALF_CEILING);
  assert.equal(HALF_CEILING % 1, 0.5, "between two whole units");
  for (const name of ["hung", "hung run"]) assert.equal(stage(name).z + HEIGHT, HALF_CEILING);
  const sloped = stage("hung slope");
  assert.ok(Math.abs(ceilingAt(slope, 301) - HEIGHT - sloped.floor(301)) < 1e-9);
  assert.ok(Math.abs(sloped.floor(sloped.y) - DROP - sloped.z) < 1e-9);
  assert.deepEqual(STAGES.filter((s) => s.hangs).map((s) => s.name),
    ["hung", "hung run", "hung slope"]);
  // [Kaori-Chani] Each stage sets the flag or clears it, so none keeps the one before's.
  const [on, off] = [true, false].map((hangs) => stageCode({ ...stage("hung"), hangs }));
  assert.deepEqual(on.flatMap((v, i) => (v === off[i] ? [] : [[v, off[i]]])), [[1, 0]]);
});

test("a lift travels through every tic read, and the bridge is under its stage", () => {
  for (const { speed, by } of Object.values(LIFTS))
    assert.ok((LEAD_TICS + READ_TICS + 10) * speed / 8 < by);
  const bridge = buildHeightMap().map.things.find((t) => t.type === BRIDGE_NUM);
  assert.deepEqual([bridge.x, bridge.y], [ROOM_X.half + WIDTH / 2, BRIDGE_Y]);
  assert.equal(stage("low bridge").z, HALF_FLOOR + BRIDGE_RISE);
  assert.match(DECORATE, new RegExp(`ZxLowBridge ${BRIDGE_NUM}[^]*Height ${BRIDGE_RISE}`));
});

test("every stage starts inside its room, its script its own", () => {
  assert.equal(new Set(STAGES.map((_, i) => stageScript(i))).size, STAGES.length);
  for (const s of STAGES) {
    assert.ok(s.room in ROOM_X && s.y > 16 && s.y < LENGTH - 16, s.name);
    const code = stageCode(s);
    assert.ok(code.includes((ROOM_X[s.room] + WIDTH / 2) * 65536), s.name);
    assert.equal(code.at(-1), PCD.TERMINATE);
    assert.equal(code.includes((LIFTS[s.room]?.from ?? s.z) * 65536), true, s.name);
  }
});

test("a player is drawn as its mirror where it has one", () => {
  const pawn = { player: 0, z: 1 }, mirror = { player: 0, z: 2, mirror: 1 };
  assert.equal(drawnRow([pawn, mirror, { player: 1 }], 0), mirror);
  assert.equal(drawnRow([pawn], 0), pawn);
  assert.equal(drawnRow(null, 0), null);
});

test("a read gives the floor of its stage, the lift's from its own sector", () => {
  const actors = { actors: [{ player: 0, y: 301, z: 150, mirror: 1 }] };
  assert.deepEqual(placesOf([{ tic: 5, replies: [actors, null] }], 0, stage("slope stand")),
    [{ tic: 5, y: 301, z: 150, floor: 150.5, mirror: true }]);
  const lifted = { sectors: [{ floor: 12.375 }] };
  assert.equal(placesOf([{ tic: 5, replies: [actors, lifted] }], 0, stage("lift"))[0].floor,
    12.375);
  assert.equal(placesOf([{ tic: 5, replies: [actors, null] }], 0, stage("lift"))[0].floor, null);
  assert.equal(placesOf([{ tic: 5, replies: [actors, null] }], 0, stage("stairs"))[0].floor, null);
  assert.deepEqual(placesOf([{ tic: 5, replies: [{ actors: [] }, null] }], 0, stage("lift")), []);
});

test("bends are none on a steady climb, gravity in a jump, and skip a missed tic", () => {
  assert.deepEqual(bends(run([0, 4, 8, 12])), [0, 0]);
  assert.deepEqual(bends(run([0, 8, 15, 21])), [-1, -1]);
  const gap = run([0, 4, 8, 12]);
  gap[3].tic++;
  assert.deepEqual(bends(gap), [0]);
  assert.equal(median([-1, -1, 9]), -1);
  assert.equal(median([]), 0);
});

test("the figures: off the floor, uneven against the server's usual, and steps back", () => {
  assert.deepEqual(heightFigures(run([9, 9, 9], 8.5), 0),
    { tics: 3, floors: 3, mean: 0.5, max: 0.5, off: 3, steps: 1, uneven: 0, back: 0 });
  // [Kaori-Chani] A 0.375 climb in whole units: steps of 0 and 1.
  const climb = heightFigures(run([0, 0, 1, 1, 0]), 0, 1);
  assert.deepEqual([climb.uneven, climb.steps, climb.back, climb.floors], [3, 3, 1, 0]);
  assert.equal(heightFigures(run([8, 7, 8]), 0, -1).back, 1);
  assert.equal(heightFigures(run([0, 8, 15, 21]), -1).uneven, 0);
});

test("a stage is judged by what it names, a few stray reads allowed", () => {
  const f = { floors: 60, off: 6, max: 0.5, steps: 58, uneven: 14, back: 0 };
  assert.deepEqual(heightFaults(stage("lift"), f), []);
  assert.deepEqual(heightFaults(stage("lift"), { ...f, off: 7, uneven: 15, back: 1 }),
    ["lift: drawn off the floor on 7 of 60 tics, 0.50 at the most",
      "lift: 15 of 58 steps uneven", "lift: 1 steps went back"]);
  const all = { ...f, off: 60, uneven: 58, back: 9 };
  assert.deepEqual(heightFaults(stage("step off"), all), ["step off: 9 steps went back"]);
  assert.equal(heightFaults(stage("slope up"), all).length, 2);
  assert.equal(heightFaults(stage("hung"), all).length, 2);
  assert.equal(heightFaults(stage("hung run"), all).length, 1);
  for (const name of ["hover", "stairs", "jump", "hung slope"])
    assert.deepEqual(heightFaults(stage(name), all), []);
});

test("a sound stage has no faults", () => {
  assert.deepEqual(stageFaults(stage("half floor"), long(8.5, 8.5, false), long(9, 8.5),
    { level3: true }), []);
  const up = run(Array.from({ length: READ_TICS }, (_, i) => i * 4));
  assert.deepEqual(stageFaults(stage("stairs"), up, up, { level3: true }), []);
  const hop = run(Array.from({ length: READ_TICS }, (_, i) => 8 + (i % 17)));
  assert.deepEqual(stageFaults(stage("jump"), hop, hop), []);
});

test("each way a fixture goes wrong is told", () => {
  const bad = (f) => [`${f}, so the fixture is invalid`];
  const flat = long(8.5, 8.5), few = run([8.5], 8.5);
  assert.deepEqual(stageFaults(stage("half floor"), few, flat),
    bad("half floor: the server was read on 1 tics"));
  assert.deepEqual(stageFaults(stage("half floor"), flat, []),
    bad("half floor: the observer was read on 0 tics"));
  assert.deepEqual(stageFaults(stage("half floor"), flat, long(9, 8.5, false), { level3: true }),
    bad("half floor: the observer drew no mirror of the player"));
  assert.deepEqual(stageFaults(stage("half floor"), long(9, 8.5), flat),
    bad("half floor: the server's player stood 0.50 off the floor"));
  assert.deepEqual(stageFaults(stage("stairs"), flat, flat),
    bad("stairs: the server's player went 0.0 units its way"));
  assert.deepEqual(stageFaults(stage("jump"), long(8), flat),
    bad("jump: the server's player never jumped"));
});

test("the line leaves out what a stage doesn't have", () => {
  const f = { floors: 2, mean: 0.5, max: 0.75, uneven: 1, steps: 9, back: 2 };
  assert.equal(figureText(f, 1), "off the floor 0.50 mean, 0.75 most; uneven 1/9, back 2");
  assert.equal(figureText({ ...f, floors: 0 }), "uneven 1/9");
});

test("legacy, level 3, and level 3 with the observer's link jittered", () => {
  assert.deepEqual(CONFIGS.map((c) => c.name), ["legacy", "snap3", "snap3jitter"]);
  assert.deepEqual(CONFIGS.map((c) => c.serverCvars.fua_snap_nolegacy), [0, 3, 3]);
  assert.equal(CONFIGS[2].jitter, `0,${JITTER_MS}`);
});
