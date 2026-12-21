// [Kaori-Chani] The missile rules scenario: its rocket, posts and gunner, the script that changes a
// species and a group, its lagged configs, and the judges of reach past each edge and of the crash.
import test from "node:test";
import assert from "node:assert/strict";
import { ACSF, PCD, SCRIPT } from "../src/acs.mjs";
import { SPECIAL } from "../src/doomnums.mjs";
import { ROCKET, MARK, GUNNER, GUNNER_ED, GUNNER_TID, KIN_POST, KIN_POST_ED, KIN_TID, THRU_POST,
  THRU_POST_ED, CRASH_POST, CRASH_POST_ED, MIRROR_POST, MIRROR_POST_ED, KIN, STRANGER,
  APROP_Species, APROP_FUA_ThruBits, MAP_SPOT, SPOT_TIDS, THRU_TID, ROCKET_RADIUS, POST_RADIUS,
  GUNNER_RADIUS, SPEED, FLY_SPRITE, SPOT_X, GUNNER_X, POST_X, SPOT_HEIGHT, LANES, LANE_BAND, LIMIT,
  APPROACH, SHORT, SPECIES_TICS, THRU_TICS, READ_TICS, LAG, DECORATE, STRINGS, SCRIPTS, CONFIGS,
  snapshotDraws, buildRulesMap, buildRulesPk3, laneOf, pastIn, furthest, rulesFaults, marksIn,
  markFaults, reachText, REUSE_GUNNER, REUSE_GUNNER_ED, REUSE_TID, HOLDER_TID, REUSE_SPOT_TID,
  REUSE_TICS, REUSE_CVARS, REUSE_HOLDER_X, reuseIds, reuseFaults }
  from "../scenarios/netmissilerules.mjs";

const section = (from) => {
  const at = DECORATE.indexOf(`Actor ${from}`);
  const next = DECORATE.indexOf("Actor ", at + 1);
  return DECORATE.slice(at, (next < 0) ? undefined : next);
};
const laneY = (name) => LANES.find((l) => l.name === name).y;
const fly = (name, x, vx = SPEED) => ({ c: ROCKET, sprite: FLY_SPRITE, x, y: laneY(name), vx });

test("a spot faces east on each scripted lane, a post ahead of each, and the starts off them all",
  () => {
    const things = buildRulesMap().things;
    const spots = things.filter((t) => t.type === MAP_SPOT);
    assert.deepEqual(spots.map((s) => [s.x, s.y, s.height, s.angle, s.id]), [
      ...["species", "thru", "crash"].map((l) => [SPOT_X, laneY(l), SPOT_HEIGHT, 0, SPOT_TIDS[l]]),
      [REUSE_HOLDER_X, laneY("reused"), undefined, 180, REUSE_SPOT_TID]]);
    const at = (ed) => things.filter((t) => t.type === ed).map((t) => [t.x, t.y, t.id]);
    assert.deepEqual(at(KIN_POST_ED), [[POST_X, laneY("species"), KIN_TID]]);
    assert.deepEqual(at(THRU_POST_ED), [[POST_X, laneY("thru"), undefined]]);
    assert.deepEqual(at(CRASH_POST_ED), [[POST_X, laneY("crash"), undefined]]);
    assert.deepEqual(at(MIRROR_POST_ED), [[POST_X, laneY("reflected"), undefined]]);
    assert.deepEqual(at(REUSE_GUNNER_ED), [[GUNNER_X, laneY("reused"), REUSE_TID]]);
    const [gunner] = things.filter((t) => t.type === GUNNER_ED);
    assert.deepEqual([gunner.x, gunner.y, gunner.angle, gunner.id, gunner.dormant],
      [GUNNER_X, laneY("reflected"), 0, GUNNER_TID, true]);
    const starts = things.filter((t) => t.type >= 1 && t.type <= 4);
    assert.equal(starts.length, 4);
    for (const s of starts) assert.equal(laneOf(s), null);
    assert.ok(buildRulesPk3().toString("latin1").includes("decorate.txt"));
  });

test("the rocket passes its own species and group 1, crashes into a marker, and does no damage",
  () => {
    const rocket = section(ROCKET);
    for (const line of ["Projectile", `Radius ${ROCKET_RADIUS}`, `Speed ${SPEED}`, "Damage 0",
      `Species "${KIN}"`, "ThruBits 1", "+THRUSPECIES", `${FLY_SPRITE.slice(0, 4)} `
      + `${FLY_SPRITE[4]} 1`, "Crash:\n    TNT1 A 0 A_SpawnItemEx(\"" + MARK + "\", 0, 0, 0, 0, 0, "
      + "0, 0, SXF_NOCHECKPOSITION | SXF_CLIENTSIDE)\n    Goto Death", "Death:\n    MISL B 8"])
      assert.ok(rocket.includes(line), line);
    for (const line of ["+CLIENTSIDEONLY", "+NOINTERACTION", "TNT1 A 3000"])
      assert.ok(section(MARK).includes(line), line);
  });

test("each post stands, the kin post shares the rocket's species, and only the crash's bleeds none",
  () => {
    for (const cls of [KIN_POST, THRU_POST, CRASH_POST, MIRROR_POST]) {
      for (const line of [`Radius ${POST_RADIUS}`, "+SOLID", "+SHOOTABLE", "+NODAMAGE"])
        assert.ok(section(cls).includes(line), `${cls} ${line}`);
    }
    assert.ok(section(KIN_POST).includes(`Species "${KIN}"`));
    assert.ok(section(THRU_POST).includes("ThruBits 1\n  +ALLOWTHRUBITS"));
    assert.ok(section(CRASH_POST).includes("+NOBLOOD"));
    assert.ok(section(MIRROR_POST).includes("+REFLECTIVE\n  +MIRRORREFLECT"));
    assert.equal(DECORATE.split("+NOBLOOD").length, 2, "only the crash post");
  });

test("the gunner fires once ahead when woken, and its east face is the reflected edge", () => {
  const gunner = section(GUNNER);
  for (const line of ["Monster", "-COUNTKILL", `Radius ${GUNNER_RADIUS}`, "+NODAMAGE",
    "+LOOKALLAROUND", `A_SpawnProjectile("${ROCKET}", 32, 0, 0, CMF_AIMDIRECTION)`])
    assert.ok(gunner.includes(line), line);
  assert.deepEqual(LANES.map((l) => [l.name, l.edge, l.dir]), [
    ["species", POST_X - POST_RADIUS, 1], ["thru", POST_X - POST_RADIUS, 1],
    ["crash", POST_X - POST_RADIUS, 1], ["reflected", GUNNER_X + GUNNER_RADIUS, -1],
    ["reused", REUSE_HOLDER_X - GUNNER_RADIUS, 1]]);
});

test("the reused lane's gunner fires only when a script sets it, and its holder is its class",
  () => {
    const gunner = section(REUSE_GUNNER);
    for (const line of ["Monster", "-COUNTKILL", `Radius ${GUNNER_RADIUS}`, "+NODAMAGE",
      "Spawn:\n    TROO A -1\n    Stop", `Fire:\n    TROO F 1 A_SpawnProjectile("${ROCKET}", 32, `
      + "0, 0, CMF_AIMDIRECTION)"])
      assert.ok(gunner.includes(line), line);
    assert.ok(!gunner.includes("A_Look"), "it never wakes by itself");
    assert.deepEqual([REUSE_TID, HOLDER_TID, REUSE_SPOT_TID], [27, 28, 34]);
  });

test("a puked script makes the kin post a stranger, fires, takes a group, and swaps a gunner",
  () => {
    assert.deepEqual(SCRIPTS.map((s) => [s.number, s.type]), [[1, SCRIPT.CLOSED]]);
    assert.deepEqual(STRINGS, [ROCKET, STRANGER, "Fire", REUSE_GUNNER]);
    const push = (...v) => v.flatMap((n) => [PCD.PUSHNUMBER, n]);
    const fire = (tid, newtid) => [...push(tid, 0, 0, SPEED * 8, 0, 0, newtid),
      PCD.SPAWNPROJECTILE];
    assert.deepEqual(SCRIPTS[0].code, [...push(KIN_TID, 20, 1), PCD.SETACTORPROPERTY,
      PCD.DELAYDIRECT, SPECIES_TICS, ...fire(SPOT_TIDS.species, 0), ...fire(SPOT_TIDS.thru,
        THRU_TID), ...fire(SPOT_TIDS.crash, 0), PCD.PUSHNUMBER, GUNNER_TID, PCD.LSPEC1,
      SPECIAL.Thing_Activate, PCD.DELAYDIRECT, THRU_TICS, ...push(THRU_TID, 56, 0),
      PCD.SETACTORPROPERTY, ...push(REUSE_TID, 2, 0), PCD.SETACTORSTATE, PCD.DROP,
      PCD.DELAYDIRECT, REUSE_TICS, PCD.PUSHNUMBER, REUSE_TID, PCD.LSPEC1, SPECIAL.Thing_Remove,
      ...push(3, REUSE_SPOT_TID, HOLDER_TID, 128), PCD.CALLFUNC, 4, ACSF.SpawnSpotForced, PCD.DROP,
      PCD.TERMINATE]);
    assert.deepEqual([APROP_Species, APROP_FUA_ThruBits], [20, 56]);
    const flight = (POST_X - POST_RADIUS - ROCKET_RADIUS - SPOT_X) / SPEED;
    assert.ok(flight - THRU_TICS > 10, "the group change leaves the post well ahead");
    const out = (POST_X - POST_RADIUS - ROCKET_RADIUS - GUNNER_X) / SPEED;
    assert.ok(READ_TICS > SPECIES_TICS + out + 2 * out + 30, "out at 20, back at 10, and the lag");
    const held = (REUSE_HOLDER_X - GUNNER_RADIUS - ROCKET_RADIUS - GUNNER_X) / SPEED;
    assert.ok(held - REUSE_TICS > 10, "the holder stands well before the rocket reaches it");
    const roundTrip = Math.max(...LAG.split(",").map(Number)) * 35 / 1000;
    assert.ok(REUSE_TICS > 3 * roundTrip, "the gunner goes well after its rocket's enter is acked");
    assert.ok(READ_TICS > SPECIES_TICS + THRU_TICS + held + 30, "and its flight is read");
  });

test("the configs are legacy, then level 3, each client at 150 ms", () => {
  assert.deepEqual(CONFIGS.map((c) => c.name), ["legacy", "snap3"]);
  assert.deepEqual(CONFIGS.map((c) => c.serverCvars.fua_snap_nolegacy), [0, 3]);
  for (const c of CONFIGS) assert.deepEqual([c.players, c.observers, c.lag], [1, 1, LAG]);
  assert.equal(LAG, "150,150");
  assert.deepEqual(CONFIGS.map(snapshotDraws), [false, true]);
  assert.deepEqual(REUSE_CVARS, { fua_dev_reusenetids: 1 });
  for (const c of CONFIGS) assert.equal(c.serverCvars.fua_dev_reusenetids, 1, c.name);
  assert.equal(snapshotDraws(undefined), false);
});

test("pastIn reads rockets in flight against their edges, the reflected one only going west",
  () => {
    const rows = [fly("species", 760), { ...fly("thru", 900), sprite: "MISLB" },
      fly("crash", 700), fly("crash", 740), fly("reflected", 300), fly("reflected", 262, -10),
      { c: ROCKET, sprite: FLY_SPRITE, x: 2000, y: 64, vx: 1 }, { c: MARK, x: 0, y: 256 }];
    assert.deepEqual(pastIn(rows), {
      species: 760 + ROCKET_RADIUS - (POST_X - POST_RADIUS),
      crash: 740 + ROCKET_RADIUS - (POST_X - POST_RADIUS),
      reflected: GUNNER_X + GUNNER_RADIUS - (262 - ROCKET_RADIUS),
    });
    assert.deepEqual(pastIn([{ ...fly("reflected", 270), vx: undefined }]), {});
    assert.equal(laneOf({ y: laneY("thru") + LANE_BAND - 1 }).name, "thru");
    assert.equal(laneOf({ y: laneY("thru") + LANE_BAND }), null);
    assert.deepEqual(pastIn(undefined), {});
  });

test("furthest takes each lane's furthest reach and counts the reads that held it", () => {
  const lanes = furthest([[], [fly("thru", 600)], [fly("thru", 760), fly("species", 700)],
    [fly("thru", 740)]]);
  assert.deepEqual(lanes.thru, { past: 760 + ROCKET_RADIUS - (POST_X - POST_RADIUS), seen: 3 });
  assert.deepEqual(lanes.species, { past: 700 + ROCKET_RADIUS - (POST_X - POST_RADIUS), seen: 1 });
  assert.deepEqual(lanes.reflected, { past: null, seen: 0 });
});

const lanesOf = (pasts) => Object.fromEntries(LANES.map((l) => [l.name,
  pasts[l.name] === undefined ? { past: null, seen: 0 } : { past: pasts[l.name], seen: 20 }]));

test("a stop may fall a tic's travel short, the server's of its edge, a client's of the server's",
  () => assert.deepEqual([SPEED, APPROACH, SHORT, LIMIT], [20, 40, 28, 8]));

test("the server faults a lane past the limit, one never near, and one with no flight", () => {
  assert.deepEqual(rulesFaults(lanesOf({ species: 0, thru: LIMIT, crash: -3,
    reflected: -APPROACH, reused: 0 }), READ_TICS), []);
  assert.deepEqual(rulesFaults(lanesOf({ species: 90, thru: -APPROACH - 1, crash: 0 }),
    READ_TICS), [
    `the species lane's ${ROCKET} reached 90.0 units past its edge, over the ${LIMIT} allowed `
      + "(20 reads held it)",
    `the thru lane's ${ROCKET} came no nearer than ${(APPROACH + 1).toFixed(1)} units short of `
      + "its edge",
    `the reflected lane never showed ${ROCKET} in flight in ${READ_TICS} tics`,
    `the reused lane never showed ${ROCKET} in flight in ${READ_TICS} tics`,
  ]);
});

test("a drawn client faults a lane short of the server's reach by more than SHORT, or past it",
  () => {
    const server = lanesOf({ species: 0, thru: -5, crash: 0, reflected: 0, reused: 0 });
    assert.deepEqual(rulesFaults(lanesOf({ species: -SHORT, thru: 60, crash: -SHORT - 1,
      reflected: 12.5, reused: 400 }), 130, server), [
      `the thru lane's ${ROCKET} reached 60.0 units past its edge, over the ${LIMIT} allowed `
        + "(20 reads held it)",
      `the crash lane's ${ROCKET} stopped ${(SHORT + 1).toFixed(1)} units short of the server's `
        + `furthest reach, over the ${SHORT} allowed`,
      `the reflected lane's ${ROCKET} reached 12.5 units past its edge, over the ${LIMIT} `
        + "allowed (20 reads held it)",
      `the reused lane's ${ROCKET} reached 400.0 units past its edge, over the ${LIMIT} allowed `
        + "(20 reads held it)",
    ]);
  });

test("a client the snapshot doesn't draw for is judged only on each lane's flight", () => {
  const server = lanesOf({ species: 0, thru: 0, crash: 0, reflected: 0, reused: 0 });
  const legacy = lanesOf({ species: 100, thru: -100, crash: 0, reflected: 100, reused: 0 });
  assert.deepEqual(rulesFaults(legacy, 130, server, false), []);
  assert.deepEqual(rulesFaults(lanesOf({ species: 0 }), 130, server, false), [
    `the thru lane never showed ${ROCKET} in flight in 130 tics`,
    `the crash lane never showed ${ROCKET} in flight in 130 tics`,
    `the reflected lane never showed ${ROCKET} in flight in 130 tics`,
    `the reused lane never showed ${ROCKET} in flight in 130 tics`]);
  assert.equal(rulesFaults(legacy, 130, server).length, 3);
  assert.equal(rulesFaults(legacy, 130, null, false).length, 3, "the server is judged in full");
});

test("marksIn counts the markers on the crash lane and off it", () => {
  const mark = (y) => ({ c: MARK, x: 750, y });
  assert.deepEqual(marksIn([mark(laneY("crash")), mark(laneY("crash") + 10), mark(laneY("thru")),
    mark(64), fly("crash", 700)]), { crash: 2, off: 2 });
  assert.deepEqual(marksIn(undefined), { crash: 0, off: 0 });
});

test("the server makes no marker, a drawn client shows the one crash, a legacy one isn't judged",
  () => {
    assert.deepEqual(markFaults({ crash: 0, off: 0 }, true, true), []);
    assert.deepEqual(markFaults({ crash: 1, off: 1 }, true, false),
      [`it made 2 ${MARK}, which only a client makes`]);
    assert.deepEqual(markFaults({ crash: 1, off: 0 }, false, true), []);
    assert.deepEqual(markFaults({ crash: 0, off: 2 }, false, true), [
      `the crash lane shows 0 ${MARK}, not the 1 its NOBLOOD post's crash spawns`,
      `2 ${MARK} stand off the crash lane`]);
    assert.deepEqual(markFaults({ crash: 0, off: 2 }, false, false), []);
  });

test("the PASS and FAIL lines give each machine's furthest reach by lane and its markers", () => {
  assert.equal(reachText([["the server", lanesOf({ species: -5, thru: -4.25, crash: -1,
    reflected: -9, reused: -2 }), { crash: 0, off: 0 }], ["the player's client",
    lanesOf({ thru: 0.25 }), { crash: 1, off: 0 }]]),
  "the server species -5.0, thru -4.3, crash -1.0, reflected -9.0, reused -2.0, marks 0/0; the "
    + "player's client species none, thru 0.3, crash none, reflected none, reused none, marks 1/0");
});

test("reuseIds reads the gunner's id first and the holder's last on the reused lane", () => {
  const y = laneY("reused");
  const gunner = { c: REUSE_GUNNER, x: GUNNER_X, y, netid: 73 };
  const holder = { c: REUSE_GUNNER, x: REUSE_HOLDER_X, y, netid: 73 };
  const stray = { c: REUSE_GUNNER, x: REUSE_HOLDER_X, y: laneY("reflected"), netid: 9 };
  assert.deepEqual(reuseIds([[gunner], [gunner], [holder, stray], [{ ...holder, netid: 74 }]]),
    { gunner: 73, holder: 74 });
  assert.deepEqual(reuseIds([[gunner], [holder]]), { gunner: 73, holder: 73 });
  assert.deepEqual(reuseIds([[stray], []]), { gunner: null, holder: null });
});

test("the server faults a holder that didn't take its gunner's id", () => {
  assert.deepEqual(reuseFaults({ gunner: 73, holder: 73 }), []);
  assert.deepEqual(reuseFaults({ gunner: 73, holder: 74 }),
    ["the reused lane's holder has id 74, not its gunner's 73, so the reuse went untested"]);
  assert.match(reuseFaults({ gunner: null, holder: null })[0], /id none, not its gunner's unread/);
});
