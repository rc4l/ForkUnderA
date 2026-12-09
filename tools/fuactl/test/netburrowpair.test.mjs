// [Kaori-Chani] The burrow pair scenario: its missiles, rooms and spots, its lagged configs, and
// the judge of whether a rocket stopped at a missile in the open and two bolts passed in a wall.
import test from "node:test";
import assert from "node:assert/strict";
import { PCD, SCRIPT } from "../src/acs.mjs";
import { ROCKET, TARGET, TARGET_ED, BOLT, BOLT_WEST, ROCKET_RADIUS, TARGET_RADIUS, SPEED,
  BOLT_SPEED, MAP_SPOT, OPEN_SPOT_TID, EAST_SPOT_TID, WEST_SPOT_TID, FLY_SPRITE, OPEN_Y, OPEN_X,
  TARGET_X, SPOT_HEIGHT, THROUGH_Y, WALL_WEST, WALL_EAST, BOLT_RUNUP, LANE_BAND, LIMIT, APPROACH,
  SHORT, READ_TICS, LAG, DECORATE, STRINGS, SCRIPTS, CONFIGS, snapshotDraws, buildPairMap,
  buildPairPk3, reachIn, furthest, pairFaults, reachText } from "../scenarios/netburrowpair.mjs";

// [Kaori-Chani] A class's block, its name ended by a space or the line's end, as one is another's
// prefix.
const at = (name) => Math.max(DECORATE.indexOf(`Actor ${name} `), DECORATE.indexOf(`Actor ${name}
`));
const section = (from, to) => DECORATE.slice(at(from), to ? at(to) : undefined);

test("the open lane's spot faces its target, and the wall's spots stand 100 off each face", () => {
  const things = buildPairMap().things;
  const spots = things.filter((t) => t.type === MAP_SPOT);
  assert.deepEqual(spots.map((t) => [t.id, t.x, t.y, t.height]), [
    [OPEN_SPOT_TID, OPEN_X, OPEN_Y, SPOT_HEIGHT],
    [EAST_SPOT_TID, WALL_WEST - BOLT_RUNUP, THROUGH_Y, SPOT_HEIGHT],
    [WEST_SPOT_TID, WALL_EAST + BOLT_RUNUP, THROUGH_Y, SPOT_HEIGHT],
  ]);
  const [target] = things.filter((t) => t.type === TARGET_ED);
  assert.deepEqual([target.x, target.y], [TARGET_X, OPEN_Y]);
  assert.ok((target.height < SPOT_HEIGHT) && (target.height + 40 > SPOT_HEIGHT + 8),
    "the rocket's height lies within the target's");
  assert.equal(things.filter((t) => t.type >= 1 && t.type <= 4).length, 4);
  assert.ok(buildPairPk3().toString("latin1").includes("decorate.txt"));
});

test("the through lane's rooms leave a 96 void between them, under BurrowDistance's 128", () => {
  const m = buildPairMap();
  assert.equal(m.sectors.length, 3);
  const xs = new Set(m.vertices.filter((v) => v.y === THROUGH_Y - 64).map((v) => v.x));
  assert.ok(xs.has(WALL_WEST) && xs.has(WALL_EAST));
  assert.equal(WALL_EAST - WALL_WEST, 96);
  assert.ok(![...xs].some((x) => (x > WALL_WEST) && (x < WALL_EAST)));
});

test("every missile burrows; the target and the bolts are shootable and in the blockmap", () => {
  const rocket = section(ROCKET, TARGET);
  for (const line of ["Projectile", "+CANBURROW", `Radius ${ROCKET_RADIUS}`, `Speed ${SPEED}`,
    "Damage 0", `${FLY_SPRITE.slice(0, 4)} ${FLY_SPRITE[4]} 1`])
    assert.ok(rocket.includes(line), line);
  assert.ok(!rocket.includes("SHOOTABLE"));
  const target = section(TARGET, BOLT);
  for (const line of [`Actor ${TARGET} ${TARGET_ED}`, "Projectile", "-NOBLOCKMAP", "+SHOOTABLE",
    "+NODAMAGE", "+CANBURROW", `Radius ${TARGET_RADIUS}`, "Speed 0", "BAL1 A -1"])
    assert.ok(target.includes(line), line);
  const bolt = section(BOLT, BOLT_WEST);
  for (const line of [`Actor ${BOLT} : ${ROCKET}`, "-NOBLOCKMAP", "+SHOOTABLE", "+NODAMAGE",
    `Speed ${BOLT_SPEED}`])
    assert.ok(bolt.includes(line), line);
  assert.ok(section(BOLT_WEST).includes(`Actor ${BOLT_WEST} : ${BOLT}`));
});

test("the bolts close at 20 a tic, under the 22 their boxes overlap, so the server meets them",
  () => {
    assert.ok(2 * BOLT_SPEED < 2 * ROCKET_RADIUS);
    assert.ok(BOLT_RUNUP + (WALL_EAST - WALL_WEST) + 2 * ROCKET_RADIUS < READ_TICS * BOLT_SPEED);
  });

test("a puked script fires the rocket east and a bolt into each face of the wall", () => {
  assert.deepEqual(STRINGS, [ROCKET, BOLT, BOLT_WEST]);
  assert.deepEqual(SCRIPTS.map((s) => [s.number, s.type]), [[1, SCRIPT.CLOSED]]);
  const fire = (tid, i, angle, speed) => [PCD.PUSHNUMBER, tid, PCD.PUSHNUMBER, i, PCD.PUSHNUMBER,
    angle, PCD.PUSHNUMBER, speed * 8, PCD.PUSHNUMBER, 0, PCD.PUSHNUMBER, 0, PCD.PUSHNUMBER, 0,
    PCD.SPAWNPROJECTILE];
  assert.deepEqual(SCRIPTS[0].code, [...fire(OPEN_SPOT_TID, 0, 0, SPEED),
    ...fire(EAST_SPOT_TID, 1, 0, BOLT_SPEED), ...fire(WEST_SPOT_TID, 2, 128, BOLT_SPEED),
    PCD.TERMINATE]);
});

test("the configs are legacy, then level 3, each client at 150 ms, only level 3 drawn", () => {
  assert.deepEqual(CONFIGS.map((c) => c.name), ["legacy", "snap3"]);
  assert.deepEqual(CONFIGS.map((c) => c.serverCvars.fua_snap_nolegacy), [0, 3]);
  assert.deepEqual(CONFIGS.map(snapshotDraws), [false, true]);
  assert.equal(snapshotDraws(undefined), false);
  for (const c of CONFIGS) assert.equal(c.lag, LAG);
});

const row = (c, x, y, sprite = FLY_SPRITE) => ({ c, x, y, sprite });

test("reachIn reads each missile in flight on its lane against its own mark", () => {
  assert.deepEqual(reachIn([row(ROCKET, 1000, OPEN_Y), row(ROCKET, 1003, OPEN_Y),
    row(BOLT, 840, THROUGH_Y), row(BOLT_WEST, 690, THROUGH_Y), row(ROCKET, 1200, OPEN_Y, "MISLB"),
    row(BOLT, 900, THROUGH_Y + LANE_BAND), row(TARGET, TARGET_X, OPEN_Y, "BAL1A")]), {
    open: 1003 + ROCKET_RADIUS - (TARGET_X - TARGET_RADIUS),
    east: 840 - ROCKET_RADIUS - WALL_EAST,
    west: WALL_WEST - 690 - ROCKET_RADIUS,
  });
  assert.deepEqual(reachIn(undefined), {});
});

test("furthest takes each missile's furthest reach and counts the reads that held it", () => {
  const f = furthest([[], [row(BOLT, 700, THROUGH_Y)], [row(BOLT, 830, THROUGH_Y)],
    [row(BOLT, 790, THROUGH_Y), row(ROCKET, 900, OPEN_Y)]]);
  assert.deepEqual(f.east, { past: 830 - ROCKET_RADIUS - WALL_EAST, seen: 3 });
  assert.deepEqual(f.open, { past: 900 + ROCKET_RADIUS - (TARGET_X - TARGET_RADIUS), seen: 1 });
  assert.deepEqual(f.west, { past: null, seen: 0 });
});

const flight = (open, east, west) => Object.fromEntries([["open", open], ["east", east],
  ["west", west]].map(([k, p]) => [k, (p === undefined) ? { past: null, seen: 0 }
  : { past: p, seen: 20 }]));

test("the server faults a rocket past the limit or never near, and a bolt that stayed in", () => {
  assert.deepEqual(pairFaults(flight(LIMIT, 0, 30), 70), []);
  assert.deepEqual(pairFaults(flight(40, -12.5, 5), 70), [
    `the open lane's ${ROCKET} reached 40.0 units past the ${TARGET}'s near edge, over the `
      + `${LIMIT} allowed (20 reads held it)`,
    `the through lane's ${BOLT} never came out of the wall: its back got no further than 12.5 `
      + "units short of the far face",
  ]);
  assert.deepEqual(pairFaults(flight(-APPROACH - 1, undefined, -3), 70), [
    `${BOLT} never showed in flight in 70 tics`,
    `the open lane's ${ROCKET} came no nearer than ${(APPROACH + 1).toFixed(1)} units short of `
      + `the ${TARGET}`,
    `the through lane's ${BOLT_WEST} never came out of the wall: its back got no further than `
      + "3.0 units short of the far face",
  ]);
});

test("a client is judged on its reach where the snapshot draws it, else on its flights", () => {
  const server = flight(-5, 40, 40);
  assert.deepEqual(pairFaults(flight(-5 - SHORT, 1, 1), 70, server), []);
  assert.deepEqual(pairFaults(flight(-100, 1, 1), 70, server), [
    `the open lane's ${ROCKET} stopped 95.0 units short of the server's furthest reach, over the `
      + `${SHORT} allowed`,
  ]);
  assert.deepEqual(pairFaults(flight(-100, 1, 1), 70, server, false), []);
  assert.deepEqual(pairFaults(flight(30, -12, -12), 70, server, false), []);
  assert.deepEqual(pairFaults(flight(30, undefined, 1), 70, server, false), [
    `${BOLT} never showed in flight in 70 tics`]);
  assert.equal(pairFaults(flight(30, -12, -12), 70, null, false).length, 3,
    "the server is judged in full");
  assert.deepEqual(pairFaults(flight(undefined, undefined, undefined), 70, server), [
    `${ROCKET} never showed in flight in 70 tics`, `${BOLT} never showed in flight in 70 tics`,
    `${BOLT_WEST} never showed in flight in 70 tics`,
  ]);
});

test("the PASS and FAIL lines give each machine's furthest reaches", () => {
  assert.equal(reachText([["the server", flight(-2.25, 40, 41)],
    ["the player's client", flight(60.5, undefined, 1)]]),
  "the server open -2.3, east bolt out 40.0, west bolt out 41.0; the player's client open 60.5, "
    + "east bolt out none, west bolt out 1.0");
});
