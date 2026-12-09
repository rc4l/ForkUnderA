// [Kaori-Chani] The allies scenario: its room, monsters, rocket and scripts, its deathmatch
// configs, and the judge of whether each machine's rocket passed the ally and stopped at the rest.
import test from "node:test";
import assert from "node:assert/strict";
import { PCD, SCRIPT } from "../src/acs.mjs";
import { SPECIAL } from "../src/doomnums.mjs";
import { ROCKET, ALLY, ALLY_ED, FOE, FOE_ED, PLAYER_TID, FRIEND_TID, ROCKET_RADIUS,
  MONSTER_RADIUS, SPEED, APROP_MASTER_TID, FLY_SPRITE, CENTRE, DISTANCE, LANES, LANE_BAND, EDGE,
  LIMIT, PASS_REACH, APPROACH, SHORT, READ_TICS, LAG, ALLIES_CVARS, DECORATE, STRINGS, SCRIPTS,
  CONFIGS, STARTS, buildAlliesMap, buildAlliesPk3, laneOf, pastIn, countIn, furthest,
  alliesFaults, frontsText, snapshotDraws } from "../scenarios/netallies.mjs";

const section = (from, to) => DECORATE.slice(DECORATE.indexOf(`Actor ${from}`),
  to ? DECORATE.indexOf(`Actor ${to}`) : undefined);
const laneNamed = (name) => LANES.find((l) => l.name === name);
const at = (name, along, sprite = FLY_SPRITE) => {
  const { dir } = laneNamed(name);
  return { c: ROCKET, sprite, x: CENTRE + dir[0] * along, y: CENTRE + dir[1] * along };
};

test("the DM starts stand off every lane, and each lane's monster its distance along it", () => {
  const things = buildAlliesMap().things;
  assert.deepEqual(things.filter((t) => (t.type === 1) || (t.type === 11))
    .map((t) => [t.type, t.x, t.y]), [[1, CENTRE, CENTRE], [11, 512, 256], [11, 1536, 256]]);
  assert.deepEqual(STARTS.map(([x, y]) => laneOf({ x, y })), [null, null]);
  const monsters = things.filter((t) => (t.type === ALLY_ED) || (t.type === FOE_ED));
  assert.deepEqual(monsters.map((t) => [laneOf(t).lane.name, laneOf(t).along, t.type, t.id]), [
    ["friend", DISTANCE, ALLY_ED, FRIEND_TID],
    ["stray", DISTANCE, ALLY_ED, undefined],
    ["foe", DISTANCE, FOE_ED, undefined],
  ]);
  assert.equal(EDGE, DISTANCE - MONSTER_RADIUS);
  assert.ok(EDGE + PASS_REACH < CENTRE - ROCKET_RADIUS, "the wall is past the friend's clearing");
  assert.ok(buildAlliesPk3().toString("latin1").includes("decorate.txt"));
});

test("the ally is friendly and the foe isn't, both never waking and taking no damage", () => {
  for (const [cls, to] of [[ALLY, FOE], [FOE, null]]) {
    for (const line of ["Monster", "-COUNTKILL", `Radius ${MONSTER_RADIUS}`, "Speed 0",
      "+NODAMAGE", "TROO A -1"])
      assert.ok(section(cls, to).includes(line), `${cls} ${line}`);
  }
  assert.ok(section(ALLY, FOE).includes("+FRIENDLY"));
  assert.ok(!section(FOE).includes("FRIENDLY"));
  const rocket = section(ROCKET, ALLY);
  for (const line of ["Projectile", `Radius ${ROCKET_RADIUS}`, `Speed ${SPEED}`, "Damage 0",
    `${FLY_SPRITE.slice(0, 4)} ${FLY_SPRITE[4]} 1`])
    assert.ok(rocket.includes(line), line);
});

test("only the first player in takes the TID, moving to the centre and mastering the friend",
  () => {
    assert.deepEqual(SCRIPTS.map((s) => [s.number, s.type]), [[1, SCRIPT.CLOSED],
      [2, SCRIPT.ENTER]]);
    const push = (...v) => v.flatMap((w) => [PCD.PUSHNUMBER, w]);
    const start = SCRIPTS[0].code.length;
    const head = [...push(0, PLAYER_TID), PCD.THINGCOUNT, PCD.IFGOTO];
    const body = [...push(0, PLAYER_TID), PCD.LSPEC1 + 1, SPECIAL.Thing_ChangeTID,
      ...push(0, CENTRE * 65536, CENTRE * 65536, 0, 0), PCD.SETACTORPOSITION, PCD.DROP,
      ...push(FRIEND_TID, APROP_MASTER_TID, PLAYER_TID), PCD.SETACTORPROPERTY];
    const end = head.length + 1 + body.length;
    assert.deepEqual(SCRIPTS[1].code(start), [...head, 8 + 4 * (start + end), ...body,
      PCD.TERMINATE]);
    assert.equal(APROP_MASTER_TID, 25);
  });

test("a puked script fires a rocket from the player down each lane at the rocket's speed", () => {
  assert.deepEqual(STRINGS, [ROCKET]);
  const fire = (angle) => [PCD.PUSHNUMBER, PLAYER_TID, PCD.PUSHNUMBER, 0, PCD.PUSHNUMBER, angle,
    PCD.PUSHNUMBER, SPEED * 8, PCD.PUSHNUMBER, 0, PCD.PUSHNUMBER, 0, PCD.PUSHNUMBER, 0,
    PCD.SPAWNPROJECTILE];
  assert.deepEqual(SCRIPTS[0].code, [...fire(0), ...fire(64), ...fire(128), PCD.TERMINATE]);
  assert.deepEqual(LANES.map((l) => [l.name, l.angle, l.dir, l.pass]), [
    ["friend", 0, [1, 0], true], ["stray", 64, [0, 1], false], ["foe", 128, [-1, 0], false]]);
  assert.equal(READ_TICS, 70);
});

test("the configs are a deathmatch with shoot-through-allies, legacy then level 3", () => {
  assert.deepEqual(CONFIGS.map((c) => c.name), ["legacy", "snap3"]);
  assert.deepEqual(CONFIGS.map((c) => c.serverCvars.fua_snap_nolegacy), [0, 3]);
  assert.deepEqual(CONFIGS.map((c) => c.serverCvars.fua_snap), [0, 1]);
  for (const c of CONFIGS) {
    assert.equal(c.lag, LAG);
    assert.deepEqual([c.serverCvars.deathmatch, c.serverCvars.sv_shootthroughallies], [1, 1]);
  }
  assert.deepEqual(ALLIES_CVARS, { deathmatch: 1, sv_shootthroughallies: 1 });
  assert.deepEqual(CONFIGS.map((c) => c.unjudged), [["friend"], undefined]);
});

test("laneOf takes the lane a row stands along, inside its band, and none behind the player",
  () => {
    assert.deepEqual(laneOf(at("friend", 25)), { lane: laneNamed("friend"), along: 25 });
    assert.equal(laneOf({ x: CENTRE + 0.5, y: CENTRE + 25 }).lane.name, "stray");
    assert.equal(laneOf({ x: CENTRE - 300, y: CENTRE + LANE_BAND - 1 }).lane.name, "foe");
    assert.equal(laneOf({ x: CENTRE - 300, y: CENTRE + LANE_BAND }), null);
    assert.equal(laneOf({ x: CENTRE, y: CENTRE - 200 }), null);
    assert.equal(laneOf({ x: CENTRE, y: CENTRE }), null);
  });

test("pastIn reads only rockets in flight, each against its lane's monster", () => {
  const rows = [at("friend", 400), at("friend", 420), at("stray", 370), at("foe", 500, "MISLB"),
    { c: ALLY, sprite: "TROOA", x: CENTRE + DISTANCE, y: CENTRE }];
  assert.deepEqual(pastIn(rows), { friend: 420 + ROCKET_RADIUS - EDGE,
    stray: 370 + ROCKET_RADIUS - EDGE });
  assert.deepEqual(pastIn([{ c: ROCKET, sprite: FLY_SPRITE, x: CENTRE, y: CENTRE - 300 }]), {});
  assert.deepEqual(pastIn(undefined), {});
});

test("countIn counts each lane's rockets in flight in one read, none off the lanes", () => {
  assert.deepEqual(countIn([at("foe", 300), at("foe", 500), at("stray", 100),
    at("friend", 200, "MISLB"), { c: ROCKET, sprite: FLY_SPRITE, x: CENTRE, y: CENTRE - 300 },
    { c: ALLY, sprite: FLY_SPRITE, x: CENTRE + 100, y: CENTRE }]), { foe: 2, stray: 1 });
  assert.deepEqual(countIn(undefined), {});
});

test("furthest takes each lane's furthest reach, the reads that held it and the most at once",
  () => {
    const lanes = furthest([[], [at("foe", 300)], [at("foe", 360), at("stray", 100)],
      [at("foe", 340), at("foe", 200)]]);
    assert.deepEqual(lanes.foe, { past: 360 + ROCKET_RADIUS - EDGE, seen: 3, most: 2 });
    assert.deepEqual(lanes.stray, { past: 100 + ROCKET_RADIUS - EDGE, seen: 1, most: 1 });
    assert.deepEqual(lanes.friend, { past: null, seen: 0, most: 0 });
  });

const lanesOf = (pasts) => Object.fromEntries(LANES.map((l) => [l.name,
  pasts[l.name] === undefined ? { past: null, seen: 0, most: 0 }
    : { past: pasts[l.name], seen: 20, most: 1 }]));

test("any machine faults a lane holding two rockets in flight at once, a second shooter's", () => {
  const two = lanesOf({ friend: PASS_REACH, stray: LIMIT, foe: 0 });
  two.foe = { ...two.foe, most: 2 };
  const fault = `the foe lane held 2 ${ROCKET}s in flight in one read, where its one shooter `
    + "fires one";
  assert.deepEqual(alliesFaults(two, 70), [fault]);
  assert.deepEqual(alliesFaults(two, 70, lanesOf({ friend: 600, stray: 0, foe: 0 }), [], false),
    [fault]);
  assert.deepEqual(alliesFaults(two, 70, null, ["foe"]), []);
});

test("a passing rocket's back must clear the ally, and a stop may fall a tic's travel short",
  () => {
    assert.equal(PASS_REACH, 62);
    assert.deepEqual([SPEED, APPROACH, SHORT, LIMIT], [50, 100, 58, 8]);
  });

test("the server faults a friend not cleared, a stop past the limit, and one never near", () => {
  assert.deepEqual(alliesFaults(lanesOf({ friend: PASS_REACH, stray: LIMIT, foe: -APPROACH }),
    70), []);
  assert.deepEqual(alliesFaults(lanesOf({ friend: 0, stray: 40, foe: -APPROACH - 1 }), 70), [
    `the friend lane's ${ROCKET} reached 0.0 units past the ally's near edge, short of the `
      + `${PASS_REACH} that clears it`,
    `the stray lane's ${ROCKET} reached 40.0 units past its monster's near edge, over the `
      + `${LIMIT} allowed (20 reads held it)`,
    `the foe lane's ${ROCKET} came no nearer than ${(APPROACH + 1).toFixed(1)} units short of `
      + "its monster",
  ]);
  assert.deepEqual(alliesFaults(lanesOf({ friend: 600 }), 70), [
    `the stray lane never showed ${ROCKET} in flight in 70 tics`,
    `the foe lane never showed ${ROCKET} in flight in 70 tics`,
  ]);
});

test("a client faults a stop short of the server's reach, and skips the lanes left unjudged",
  () => {
    const server = lanesOf({ friend: 600, stray: -10, foe: 0 });
    assert.deepEqual(alliesFaults(lanesOf({ friend: 580, stray: -10 - SHORT, foe: 3 }), 70,
      server), []);
    assert.deepEqual(alliesFaults(lanesOf({ friend: 0, stray: 300, foe: -APPROACH - 1 }), 70,
      server), [
      `the friend lane's ${ROCKET} reached 0.0 units past the ally's near edge, short of the `
        + `${PASS_REACH} that clears it`,
      `the stray lane's ${ROCKET} reached 300.0 units past its monster's near edge, over the `
        + `${LIMIT} allowed (20 reads held it)`,
      `the foe lane's ${ROCKET} stopped ${(APPROACH + 1).toFixed(1)} units short of the `
        + `server's furthest reach, over the ${SHORT} allowed`,
    ]);
    assert.deepEqual(alliesFaults(lanesOf({ friend: 0, stray: 0, foe: 0 }), 70, server,
      ["friend"]), []);
  });

test("a client the snapshot doesn't draw for is never judged short, only past the limit", () => {
  const server = lanesOf({ friend: 600, stray: 0, foe: 0 });
  const legacy = lanesOf({ friend: 0, stray: -100, foe: 20 });
  assert.deepEqual(alliesFaults(legacy, 70, server, ["friend"], false), [
    `the foe lane's ${ROCKET} reached 20.0 units past its monster's near edge, over the `
      + `${LIMIT} allowed (20 reads held it)`,
  ]);
  assert.equal(alliesFaults(legacy, 70, server, ["friend"]).length, 2);
  assert.deepEqual(CONFIGS.map(snapshotDraws), [false, true]);
  assert.equal(snapshotDraws(undefined), false);
});

test("the PASS and FAIL lines give each machine's furthest reach by lane", () => {
  assert.equal(frontsText([["the server", lanesOf({ friend: 612.25, stray: -4, foe: 1 })],
    ["the player's client", lanesOf({ stray: 0.25 })]]),
  "the server friend 612.3, stray -4.0, foe 1.0; the player's client friend none, stray 0.3, "
    + "foe none");
});
