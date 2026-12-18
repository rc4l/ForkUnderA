// [Kaori-Chani] The overshoot scenario: its gunners, missile, barrels and pillar, its lagged
// configs, and the judge of how far past each lane's target a machine's missile in flight reached.
import test from "node:test";
import assert from "node:assert/strict";
import { ACSF, PCD, SCRIPT } from "../src/acs.mjs";
import { SPECIAL } from "../src/doomnums.mjs";
import { GUNNER, GUNNER_ED, GUNNER_TID, ROCKET, BARREL, BARREL_ED, ROLLER, ROLLER_ED, CARRIER,
  CARRIER_ED, DART, DART_SPOT_TID, MAP_SPOT, DART_GAP, DART_SPEED, DART_HEIGHT, WAKE_TICS, STRINGS,
  ROCKET_RADIUS, BARREL_RADIUS, SPEED, FLY_SPRITE, GUNNER_X, BARREL_X, GRAZE, PILLAR_X,
  PILLAR_GAP, PILLAR_SIZE, ROLL_SPEED, STEP_HEIGHT, STEP_X, STEP_END, STEP_WIDTH, FFLOOR_BOTTOM,
  FFLOOR_TAG, FFLOOR_HALF, CONTROL_X, ROOM_TOP, OBSTACLE_X, SIDE_DEPTH, SIDE_BOTTOM, SIDE_TOP,
  SIDE_TAG, OBSTACLE_DEPTH, MIDTEX, DOOR_TAG, DOOR_TICS, LIFT_TAG, LIFT_HEIGHT, LIFT_X, LIFT_SIZE,
  LANES, LANE_BAND, LIMIT, APPROACH, SHORT, READ_TICS, LAG,
  DECORATE, SCRIPTS, DIVER, DIVER_ED, DIVE_PITCH, BOUNCER, BOUNCER_ED, BOUNCE_PITCH, THRU_GUNNER,
  THRU_GUNNER_ED, BOUNCE_ROCKET, THRU_ROCKET, UNBOUNCE_FLAG, THRU_FLAG, FLAG_TICS, EAST_X,
  CONFIGS, buildOvershootMap, buildOvershootPk3, laneOf, edgeOf, pastIn, furthest, touchesOf,
  overshootFaults, frontsText, chainedBefore, snapshotDraws } from "../scenarios/netovershoot.mjs";

const section = (from, to) => DECORATE.slice(DECORATE.indexOf(`Actor ${from}`),
  to ? DECORATE.indexOf(`Actor ${to}`) : undefined);
const laneY = (name) => LANES.find((l) => l.name === name).y;

test("a dormant gunner faces east on each lane, its target ahead, and the starts off them all",
  () => {
    const things = buildOvershootMap().things;
    const kinds = [GUNNER_ED, DIVER_ED, BOUNCER_ED, THRU_GUNNER_ED];
    const gunners = things.filter((t) => kinds.includes(t.type));
    assert.deepEqual(gunners.map((g) => [g.x, g.y, g.angle, g.id, g.dormant, g.type]),
      LANES.map((l) => [GUNNER_X, l.y, 0, GUNNER_TID, true, l.gunner ?? GUNNER_ED]));
    const barrels = things.filter((t) => t.type === BARREL_ED);
    assert.deepEqual(barrels.map((b) => [b.x, b.y]), [[BARREL_X, laneY("barrel")],
      [BARREL_X, laneY("graze") + GRAZE], [BARREL_X, laneY("passed")]]);
    const [roller] = things.filter((t) => t.type === ROLLER_ED);
    assert.deepEqual([roller.x, roller.y, roller.id, roller.dormant],
      [BARREL_X, laneY("rolling"), GUNNER_TID, true]);
    const starts = things.filter((t) => t.type >= 1 && t.type <= 4);
    assert.equal(starts.length, 4);
    for (const s of starts) assert.equal(laneOf(s), null);
    assert.ok(buildOvershootPk3().toString("latin1").includes("decorate.txt"));
  });

test("the pillar is a closed block whose corner stands 6 off its lane, west face at its edge",
  () => {
    const m = buildOvershootMap();
    assert.equal(m.sectors.length, 11);
    assert.equal(m.sectors[1].heightfloor, m.sectors[1].heightceiling);
    const xs = new Set(), ys = new Set();
    const front = (l) => m.sides[l.sidefront].sector;
    for (const line of m.lines.filter((l) => l.twosided && (front(l) === 1))) {
      for (const v of [line.v1, line.v2]) {
        xs.add(m.vertices[v].x);
        ys.add(m.vertices[v].y);
      }
    }
    const y0 = laneY("pillar") + PILLAR_GAP;
    assert.deepEqual([...xs].sort((a, b) => a - b), [PILLAR_X, PILLAR_X + PILLAR_SIZE]);
    assert.deepEqual([...ys].sort((a, b) => a - b), [y0, y0 + PILLAR_SIZE]);
    assert.equal(LANES.find((l) => l.name === "pillar").edge, PILLAR_X);
  });

test("the carrier stands on its lane, and the dart's spot east of it on the same lane", () => {
  const things = buildOvershootMap().things;
  const [carrier] = things.filter((t) => t.type === CARRIER_ED);
  assert.deepEqual([carrier.x, carrier.y], [BARREL_X, laneY("carried")]);
  assert.equal(carrier.id, undefined);
  const [spot] = things.filter((t) => t.type === MAP_SPOT);
  assert.deepEqual([spot.x, spot.y, spot.height, spot.id], [BARREL_X + BARREL_RADIUS + DART_GAP,
    laneY("carried"), DART_HEIGHT, DART_SPOT_TID]);
  const tics = (DART_GAP - 4) / DART_SPEED;
  assert.ok((tics > 4) && (tics < WAKE_TICS - 10), "after its mirror, well before the wake");
  const host = section(CARRIER, DART);
  for (const line of ["Monster", "-COUNTKILL", `Radius ${BARREL_RADIUS}`, "+NODAMAGE",
    "TROO A -1"])
    assert.ok(host.includes(line), line);
  const rider = section(DART);
  for (const line of [`Actor ${DART}\n`, "Projectile", `Speed ${DART_SPEED}`, "+STICKY", "Stick:",
    "BAL1 A -1"])
    assert.ok(rider.includes(line), line);
  assert.equal(LANES.find((l) => l.name === "carried").edge, BARREL_X - BARREL_RADIUS);
});

test("the graze and the pillar clip the missile's box by 5 while its centre passes beside", () => {
  assert.equal(ROCKET_RADIUS + BARREL_RADIUS - GRAZE, 5);
  assert.equal(GRAZE - BARREL_RADIUS, 6);
  assert.equal(ROCKET_RADIUS - PILLAR_GAP, 5);
  assert.ok(PILLAR_GAP > 0);
});

test("the diver fires 4 degrees down, so its missile strikes the floor midway along its lane",
  () => {
    const diver = section(DIVER, ROCKET);
    for (const line of [`Actor ${DIVER} : ${GUNNER} ${DIVER_ED}`, "See:",
      `A_SpawnProjectile("${ROCKET}", 32, 0, 0, CMF_AIMDIRECTION, ${DIVE_PITCH})`])
      assert.ok(diver.includes(line), line);
    const strike = GUNNER_X + 32 / Math.tan(DIVE_PITCH * Math.PI / 180);
    assert.ok((strike > 500) && (strike < 700), `${strike}`);
    const floor = laneY("floor");
    assert.ok(floor - laneY("carried") >= 2 * LANE_BAND);
    const top = Math.max(...buildOvershootMap().vertices.map((v) => v.y));
    assert.ok(top - floor >= LANE_BAND + ROCKET_RADIUS, `${top}`);
  });

test("the step-up strip's edge stands 6 off its lane, under the dive's path from above its floor",
  () => {
    const m = buildOvershootMap();
    const strip = m.sectors[2];
    assert.equal(strip.heightfloor, STEP_HEIGHT);
    const ys = new Set(m.lines.filter((l) => l.twosided && (m.sides[l.sidefront].sector === 2))
      .flatMap((l) => [m.vertices[l.v1].y, m.vertices[l.v2].y]));
    const y0 = laneY("stepup") + PILLAR_GAP;
    assert.deepEqual([...ys].sort((a, b) => a - b), [y0, y0 + STEP_WIDTH]);
    assert.ok(PILLAR_GAP < ROCKET_RADIUS, "the box overlaps the strip, the centre doesn't");
    const slope = Math.tan(DIVE_PITCH * Math.PI / 180);
    assert.ok(32 - (STEP_X - GUNNER_X) * slope > STEP_HEIGHT + 4, "it crosses the line high");
    const strike = GUNNER_X + (32 - STEP_HEIGHT) / slope;
    assert.ok((strike > STEP_X + SPEED) && (strike < STEP_END), `${strike}`);
    assert.ok(GUNNER_X + 32 / slope - strike > 4 * SPEED, "the centre's floor lies far beyond");
    assert.ok(laneY("ffloor") - y0 - STEP_WIDTH >= LANE_BAND);
  });

test("the 3D-floor lane's slab spans its lane, a solid 3D floor from its control sector", () => {
  const m = buildOvershootMap();
  const target = m.sectors[3], control = m.sectors[4];
  assert.equal(target.id, FFLOOR_TAG);
  assert.equal(target.heightfloor, 0);
  assert.deepEqual([control.heightfloor, control.heightceiling], [FFLOOR_BOTTOM, STEP_HEIGHT]);
  const setter = m.lines.filter((l) => (l.special === SPECIAL.Sector_Set3DFloor)
    && (l.arg0 === FFLOOR_TAG));
  assert.equal(setter.length, 1);
  assert.deepEqual([setter[0].arg0, setter[0].arg1, setter[0].arg3], [FFLOOR_TAG, 1, 255]);
  assert.equal(m.sides[setter[0].sidefront].sector, 4);
  assert.ok(FFLOOR_HALF > ROCKET_RADIUS + LANE_BAND / 2);
  assert.ok(CONTROL_X > EAST_X, "the control sector stands outside the room");
  assert.ok(ROOM_TOP - laneY("ffloor") - FFLOOR_HALF >= LANE_BAND);
});

test("the level lanes' obstacles span their lanes: a tall slab, two midtextures, a door",
  () => {
    const m = buildOvershootMap();
    const slab = m.sectors.findIndex((s) => s.id === SIDE_TAG);
    const control = m.lines.filter((l) => (l.special === SPECIAL.Sector_Set3DFloor)
      && (l.arg0 === SIDE_TAG));
    assert.equal(control.length, 1);
    const cs = m.sectors[m.sides[control[0].sidefront].sector];
    assert.deepEqual([cs.heightfloor, cs.heightceiling], [SIDE_BOTTOM, SIDE_TOP]);
    assert.ok(slab > 0);
    assert.ok((SIDE_BOTTOM < 32) && (SIDE_TOP > 32 + 24), "a level rocket meets its side");
    const mids = m.lines.filter((l) => l.midtex3d);
    assert.deepEqual(mids.map((l) => [m.vertices[l.v1].x, !!l.midtex3dimpassible]),
      [[OBSTACLE_X, false], [OBSTACLE_X, true]]);
    for (const l of mids) {
      assert.equal(l.dontpegbottom, true, "it stands on the floor, across the rocket's height");
      assert.equal(m.sides[l.sidefront].texturemiddle, MIDTEX);
      assert.equal(m.sides[l.sideback].texturemiddle, MIDTEX);
    }
    assert.equal(m.sectors.filter((s) => s.id === DOOR_TAG).length, 1);
    const lift = m.sectors.find((s) => s.id === LIFT_TAG);
    assert.equal(lift.heightfloor, LIFT_HEIGHT);
    assert.ok(LIFT_X + LIFT_SIZE < EAST_X);
    assert.ok(32 + LIFT_SIZE < laneY("barrel") - LANE_BAND, "the lift stands off the lanes");
    assert.ok(FFLOOR_HALF > ROCKET_RADIUS + LANE_BAND / 2);
    assert.ok(ROOM_TOP - laneY("door") - FFLOOR_HALF >= LANE_BAND);
  });

test("the door shuts ahead of its rocket, after the lift starts and the gunners wake", () => {
  const code = SCRIPTS[0].code;
  assert.equal(SPECIAL.Ceiling_LowerInstant, 193);
  const lift = code.indexOf(SPECIAL.Plat_PerpetualRaise);
  const wake = code.indexOf(SPECIAL.Thing_Activate);
  const door = code.indexOf(SPECIAL.Ceiling_LowerInstant);
  assert.ok((lift >= 0) && (lift < wake) && (wake < door));
  assert.equal(code[code.indexOf(DOOR_TICS, wake)], DOOR_TICS);
  const flight = (OBSTACLE_X - ROCKET_RADIUS - GUNNER_X) / SPEED;
  assert.ok(DOOR_TICS + 4 < flight, `shut at ${DOOR_TICS}, the rocket there at ${flight}`);
});

test("the bouncer's missile bounces off floors and the thru gunner's stops at actors, by class",
  () => {
    assert.ok(section(BOUNCER, THRU_GUNNER).includes(
      `A_SpawnProjectile("${BOUNCE_ROCKET}", 32, 0, 0, CMF_AIMDIRECTION, ${BOUNCE_PITCH})`));
    assert.ok(section(THRU_GUNNER, ROCKET).includes(
      `A_SpawnProjectile("${THRU_ROCKET}", 32, 0, 0, CMF_AIMDIRECTION)\n`));
    const bounce = section(BOUNCE_ROCKET, THRU_ROCKET), thru = section(THRU_ROCKET, BARREL);
    for (const [s, cls, n] of [[bounce, BOUNCE_ROCKET, 2], [thru, THRU_ROCKET, 3]]) {
      for (const line of [`Actor ${cls} : ${ROCKET}`, `MISL A 1 ACS_ExecuteAlways(${n}, 0)`,
        "Fly:\n    MISL A 1\n    Loop"])
        assert.ok(s.includes(line), `${cls} ${line}`);
    }
    assert.ok(bounce.includes(`+${UNBOUNCE_FLAG}`));
    assert.ok(!thru.includes("+"), "the class stops at actors");
    const pitch = BOUNCE_PITCH * Math.PI / 180;
    const strike = GUNNER_X + 32 / Math.tan(pitch);
    assert.ok((strike > BARREL_X) && (strike < EAST_X - 5 * SPEED), `${strike}`);
    assert.ok(FLAG_TICS + 10 < 32 / (SPEED * Math.sin(pitch)), "the flag long before the floor");
    assert.ok(FLAG_TICS + 10 < (BARREL_X - BARREL_RADIUS - ROCKET_RADIUS - GUNNER_X) / SPEED,
      "and long before the barrel");
    assert.equal(LANES.find((l) => l.name === "passed").edge, EAST_X);
    assert.ok(LANES.find((l) => l.name === "unbounce").struck);
  });

test("touchesOf takes each floor lane's missile where it first stands out of flight", () => {
  const y = laneY("floor");
  const flying = { c: ROCKET, sprite: FLY_SPRITE, x: 560, y };
  const struck = { c: ROCKET, sprite: "MISLB", x: 588.5, y };
  const bounced = { c: BOUNCE_ROCKET, sprite: "MISLB", x: 1040, y: laneY("unbounce") };
  assert.deepEqual(touchesOf([[flying], [struck], [{ ...struck, x: 600 }, bounced]]),
    { floor: 588.5, unbounce: 1040 });
  assert.deepEqual(touchesOf([[flying, { ...struck, y: laneY("barrel") }]]), {});
  assert.deepEqual(touchesOf([[{ ...struck, c: BARREL }], undefined]), {});
  assert.deepEqual(touchesOf(undefined), {});
  const lane = LANES.find((l) => l.name === "floor");
  assert.equal(edgeOf(lane, [], { floor: 588.5 }), 588.5 + ROCKET_RADIUS);
  assert.equal(edgeOf(lane, [], { unbounce: 1040 }), null);
  assert.equal(edgeOf(lane, []), null);
  const passing = { c: THRU_ROCKET, sprite: FLY_SPRITE, x: 1500, y: laneY("passed") };
  assert.deepEqual(pastIn([flying, passing], { floor: 588.5 }),
    { floor: 560 - 588.5, passed: 1500 + ROCKET_RADIUS - EAST_X });
  assert.deepEqual(pastIn([flying]), {});
  assert.deepEqual(furthest([[flying], [{ ...flying, x: 610 }]], { floor: 588.5 }).floor,
    { past: 610 - 588.5, seen: 2 });
});

test("the missile flies at 50 and does no damage, and the barrels stop it", () => {
  assert.ok(section(GUNNER, ROCKET).includes(
    `A_SpawnProjectile("${ROCKET}", 32, 0, 0, CMF_AIMDIRECTION)`));
  const rocket = section(ROCKET, BARREL);
  for (const line of ["Projectile", `Radius ${ROCKET_RADIUS}`, "Speed 50", "Damage 0",
    `${FLY_SPRITE.slice(0, 4)} ${FLY_SPRITE[4]} 1`])
    assert.ok(rocket.includes(line), line);
  for (const [cls, to] of [[BARREL, ROLLER], [ROLLER, null]]) {
    for (const line of [`Radius ${BARREL_RADIUS}`, "+NODAMAGE"])
      assert.ok(section(cls, to).includes(line), `${cls} ${line}`);
  }
  assert.ok(section(BARREL, ROLLER).includes("+SOLID"));
  assert.ok(section(BARREL, ROLLER).includes("+SHOOTABLE"));
});

test("the rolling barrel holds until woken, then rolls west at its speed", () => {
  const roller = section(ROLLER);
  for (const line of [`Actor ${ROLLER} ${ROLLER_ED}`, "Monster", "-COUNTKILL", "Speed 0",
    "BAR1 A -1", "Active:",
    `BAR1 A 1 A_ChangeVelocity(-${ROLL_SPEED}, 0, 0, CVF_REPLACE)\n    Loop`])
    assert.ok(roller.includes(line), line);
});

test("a puked script fires the dart, starts the lift, wakes the gunners and shuts the door", () => {
  assert.deepEqual(SCRIPTS.map((s) => [s.number, s.type]),
    [[1, SCRIPT.CLOSED], [2, SCRIPT.CLOSED], [3, SCRIPT.CLOSED]]);
  assert.deepEqual(STRINGS, [DART, UNBOUNCE_FLAG, THRU_FLAG]);
  for (const [s, flag, on] of [[SCRIPTS[1], UNBOUNCE_FLAG, 0], [SCRIPTS[2], THRU_FLAG, 1]]) {
    assert.deepEqual(s.code, [PCD.DELAYDIRECT, FLAG_TICS - 1, PCD.PUSHNUMBER, 0, PCD.PUSHNUMBER,
      STRINGS.indexOf(flag), PCD.PUSHNUMBER, on, PCD.CALLFUNC, 3, ACSF.SetActorFlag, PCD.DROP,
      PCD.TERMINATE]);
  }
  assert.deepEqual(SCRIPTS[0].code, [PCD.PUSHNUMBER, DART_SPOT_TID, PCD.PUSHNUMBER, 0,
    PCD.PUSHNUMBER, 128, PCD.PUSHNUMBER, DART_SPEED * 8, PCD.PUSHNUMBER, 0, PCD.PUSHNUMBER, 0,
    PCD.PUSHNUMBER, 0, PCD.SPAWNPROJECTILE, PCD.DELAYDIRECT, WAKE_TICS, PCD.PUSHNUMBER,
    LIFT_TAG, PCD.PUSHNUMBER, 32, PCD.PUSHNUMBER, 35, PCD.LSPEC1 + 2, SPECIAL.Plat_PerpetualRaise,
    PCD.PUSHNUMBER, GUNNER_TID, PCD.LSPEC1, SPECIAL.Thing_Activate, PCD.DELAYDIRECT, DOOR_TICS,
    PCD.PUSHNUMBER, DOOR_TAG, PCD.PUSHNUMBER, 0, PCD.PUSHNUMBER, 32, PCD.LSPEC1 + 2,
    SPECIAL.Ceiling_LowerInstant, PCD.TERMINATE]);
  assert.equal(WAKE_TICS, 20);
  assert.equal(READ_TICS, 70);
});

test("a machine's chain counts only from a read before its carried missile came within a tic",
  () => {
    const y = laneY("carried");
    const carrier = (stuck) => ({ c: CARRIER, x: BARREL_X, y, stuck });
    const near = { c: ROCKET, sprite: FLY_SPRITE, x: BARREL_X - BARREL_RADIUS - ROCKET_RADIUS
      - SPEED + 1, y };
    const far = { c: ROCKET, sprite: FLY_SPRITE, x: 500, y };
    assert.equal(chainedBefore([[carrier(undefined)], [carrier(1)], [near]]), true);
    assert.equal(chainedBefore([[carrier(0), far], [carrier(2), far]]), true);
    assert.equal(chainedBefore([[carrier(0)], [carrier(1), near]]), false);
    assert.equal(chainedBefore([[carrier(0)], [far]]), false);
    assert.equal(chainedBefore([[], undefined]), false);
  });

test("the configs are legacy, then level 3, each client at 150 ms", () => {
  assert.deepEqual(CONFIGS.map((c) => c.name), ["legacy", "snap3"]);
  assert.deepEqual(CONFIGS.map((c) => c.serverCvars.fua_snap_nolegacy), [0, 3]);
  for (const c of CONFIGS) assert.equal(c.lag, LAG);
  assert.equal(LAG, "150,150");
});

test("laneOf finds a row's lane inside the band, and edgeOf its target's near edge", () => {
  assert.equal(laneOf({ y: laneY("graze") + GRAZE }).name, "graze");
  assert.equal(laneOf({ y: laneY("pillar") - LANE_BAND + 1 }).name, "pillar");
  assert.equal(laneOf({ y: laneY("barrel") + LANE_BAND }), null);
  const rolling = LANES.find((l) => l.name === "rolling");
  assert.equal(edgeOf(LANES[0], []), BARREL_X - BARREL_RADIUS);
  assert.equal(edgeOf(rolling, [{ c: BARREL, x: 900 }, { c: ROLLER, x: 960 }]),
    960 - BARREL_RADIUS);
  assert.equal(edgeOf(rolling, [{ c: BARREL, x: 900 }]), null);
  assert.equal(edgeOf(rolling, undefined), null);
});

test("pastIn reads only missiles in flight, each against its lane's target in that read", () => {
  const rows = [
    { c: ROCKET, sprite: FLY_SPRITE, x: 1000, y: laneY("barrel") },
    { c: ROCKET, sprite: "MISLB", x: 1100, y: laneY("graze") },
    { c: ROCKET, sprite: FLY_SPRITE, x: 940, y: laneY("rolling") },
    { c: ROLLER, x: 950, y: laneY("rolling") },
    { c: ROCKET, sprite: FLY_SPRITE, x: 990, y: laneY("pillar") },
    { c: ROCKET, sprite: FLY_SPRITE, x: 995, y: laneY("pillar") },
    { c: ROCKET, sprite: FLY_SPRITE, x: 2000, y: 64 },
  ];
  assert.deepEqual(pastIn(rows), {
    barrel: 1000 + ROCKET_RADIUS - (BARREL_X - BARREL_RADIUS),
    rolling: 940 + ROCKET_RADIUS - (950 - BARREL_RADIUS),
    pillar: 995 + ROCKET_RADIUS - PILLAR_X,
  });
  assert.deepEqual(pastIn([{ c: ROCKET, sprite: FLY_SPRITE, x: 940, y: laneY("rolling") }]), {});
  assert.deepEqual(pastIn(undefined), {});
});

test("furthest takes each lane's furthest reach and counts the reads that held it", () => {
  const at = (name, x) => ({ c: ROCKET, sprite: FLY_SPRITE, x, y: laneY(name) });
  const reads = [[], [at("graze", 900)], [at("graze", 1010), at("pillar", 980)],
    [at("graze", 1003)]];
  const lanes = furthest(reads);
  assert.deepEqual(lanes.graze, { past: 1010 + ROCKET_RADIUS - (BARREL_X - BARREL_RADIUS),
    seen: 3 });
  assert.deepEqual(lanes.pillar, { past: 980 + ROCKET_RADIUS - PILLAR_X, seen: 1 });
  assert.deepEqual(lanes.barrel, { past: null, seen: 0 });
});

const lanesOf = (pasts) => Object.fromEntries(LANES.map((l) => [l.name,
  pasts[l.name] === undefined ? { past: null, seen: 0 } : { past: pasts[l.name], seen: 20 }]));
// [Kaori-Chani] The level lanes' obstacles at one reach each, and the line for one never shown.
const LEVEL = ["ffside", "midtex", "midpass", "door"];
const level = (past) => Object.fromEntries(LEVEL.map((name) => [name, past]));
const neverShown = (names) => names.map((n) => `the ${n} lane never showed ${ROCKET} in flight `
  + "in 70 tics");

test("a stop may fall a tic's travel short, the server's of its target, a client's of the server's",
  () => {
    assert.ok(section(ROCKET, BARREL).includes(`Speed ${SPEED}`));
    assert.deepEqual([SPEED, APPROACH, SHORT], [50, 100, 58]);
  });

test("the server faults a lane past the limit, one never near, and one with no flight", () => {
  assert.deepEqual(overshootFaults(lanesOf({ barrel: 0, graze: LIMIT, rolling: -3,
    pillar: -APPROACH, carried: 1, floor: -40, unbounce: -20, passed: -30, stepup: -10,
    ffloor: -10, ...level(-10) }), 70), []);
  assert.deepEqual(overshootFaults(lanesOf({ barrel: 0, graze: 55, rolling: -APPROACH - 1,
    carried: 0, floor: 0, unbounce: 0, passed: 0, stepup: 0, ffloor: 0, ...level(0) }), 70), [
    `the graze lane's ${ROCKET} reached 55.0 units past its target's near edge, over the `
      + `${LIMIT} allowed (20 reads held it)`,
    `the rolling lane's ${ROCKET} came no nearer than ${(APPROACH + 1).toFixed(1)} units short `
      + "of its target",
    `the pillar lane never showed ${ROCKET} in flight in 70 tics`,
  ]);
});

test("a client faults a lane short of the server's reach by more than SHORT, not of its target",
  () => {
    const server = lanesOf({ barrel: -10, graze: -52.5, rolling: -48.5, pillar: 0, carried: 0,
      floor: -20, unbounce: -20, passed: -25, stepup: -20, ffloor: -20, ...level(-20) });
    assert.deepEqual(overshootFaults(lanesOf({ barrel: -10 - SHORT, graze: -61, rolling: -61,
      pillar: -APPROACH - 1, carried: 0, floor: 1, unbounce: 0, passed: -30, stepup: 0,
      ffloor: 0, ...level(0) }), 70, server), [
      `the pillar lane's ${ROCKET} stopped ${(APPROACH + 1).toFixed(1)} units short of the `
        + `server's furthest reach, over the ${SHORT} allowed`,
    ]);
    assert.deepEqual(overshootFaults(lanesOf({ barrel: 20, graze: -200 }), 70,
      lanesOf({ barrel: 0 })), [
      `the barrel lane's ${ROCKET} reached 20.0 units past its target's near edge, over the `
        + `${LIMIT} allowed (20 reads held it)`,
      `the rolling lane never showed ${ROCKET} in flight in 70 tics`,
      `the pillar lane never showed ${ROCKET} in flight in 70 tics`,
      `the carried lane never showed ${ROCKET} in flight in 70 tics`,
      `the floor lane never showed ${ROCKET} in flight in 70 tics`,
      `the unbounce lane never showed ${ROCKET} in flight in 70 tics`,
      `the passed lane never showed ${ROCKET} in flight in 70 tics`,
      `the stepup lane never showed ${ROCKET} in flight in 70 tics`,
      `the ffloor lane never showed ${ROCKET} in flight in 70 tics`,
      ...neverShown(LEVEL),
    ]);
  });

test("a client the snapshot doesn't draw for is judged only on each lane's flight", () => {
  const server = lanesOf({ barrel: 0, graze: 0, rolling: 0, pillar: 0, carried: 0, floor: 0,
    unbounce: 0, passed: 0, stepup: 0, ffloor: 0, ...level(0) });
  const legacy = lanesOf({ barrel: -100, graze: -100, rolling: -100, pillar: -100, carried: 20,
    floor: 250, unbounce: -100, passed: -500, stepup: 230, ffloor: 230, ...level(0) });
  assert.deepEqual(overshootFaults(legacy, 70, server, false), []);
  assert.deepEqual(overshootFaults(lanesOf({ barrel: 20, graze: 20, rolling: 20 }), 70, server,
    false), [`the pillar lane never showed ${ROCKET} in flight in 70 tics`,
    `the carried lane never showed ${ROCKET} in flight in 70 tics`,
    `the floor lane never showed ${ROCKET} in flight in 70 tics`,
    `the unbounce lane never showed ${ROCKET} in flight in 70 tics`,
    `the passed lane never showed ${ROCKET} in flight in 70 tics`,
    `the stepup lane never showed ${ROCKET} in flight in 70 tics`,
    `the ffloor lane never showed ${ROCKET} in flight in 70 tics`, ...neverShown(LEVEL)]);
  assert.equal(overshootFaults(legacy, 70, server).length, 10);
  assert.equal(overshootFaults(legacy, 70, null, false).length, 5, "the server is judged in full");
  assert.deepEqual(CONFIGS.map(snapshotDraws), [false, true]);
  assert.equal(snapshotDraws(undefined), false);
});

test("the PASS and FAIL lines give each machine's furthest reach by lane", () => {
  assert.equal(frontsText([["the server", lanesOf({ barrel: -5, graze: -4.25, rolling: -1,
    pillar: -9, carried: -2, floor: -3, unbounce: -6, passed: -7, stepup: -8, ffloor: -1,
    ...level(-4) })], ["the player's client", lanesOf({ barrel: 0.25 })]]),
  "the server barrel -5.0, graze -4.3, rolling -1.0, pillar -9.0, carried -2.0, floor -3.0, "
    + "unbounce -6.0, passed -7.0, stepup -8.0, ffloor -1.0, ffside -4.0, midtex -4.0, "
    + "midpass -4.0, door -4.0; the player's client barrel 0.3, graze none, rolling none, "
    + "pillar none, carried none, floor none, unbounce none, passed none, stepup none, "
    + "ffloor none, ffside none, midtex none, midpass none, door none");
});
