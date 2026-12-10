// [Kaori-Chani] The death-spawn scenario: its gunners, rocket, post and markers, its configs, and
// the judge of each machine's markers against the server's deaths.
import test from "node:test";
import assert from "node:assert/strict";
import { PCD, SCRIPT } from "../src/acs.mjs";
import { SPECIAL } from "../src/doomnums.mjs";
import { GUNNER, GUNNER_ED, GUNNER_TID, ROCKET, POST, POST_ED, HEAD, TAIL, HEADS, LANES,
  GUNNER_X, LANE_BAND, VOLLEY, GAP_TICS, DEATH_TICS, DEATH_SPRITE, READ_TICS, DECORATE, SCRIPTS,
  CONFIGS, buildDeathMap, buildDeathPk3, laneOf, deathCounts, serverFaults, clientFaults,
  countsText } from "../scenarios/netdeathspawn.mjs";

const section = (from, to) => DECORATE.slice(DECORATE.indexOf(`Actor ${from}`),
  to ? DECORATE.indexOf(`Actor ${to}`) : undefined);

test("a dormant gunner on each lane faces east, the post on the actor lane, the starts off both",
  () => {
    const things = buildDeathMap().things;
    const gunners = things.filter((t) => t.type === GUNNER_ED);
    assert.deepEqual(gunners.map((g) => [g.x, g.y, g.angle, g.id, g.dormant]),
      LANES.map((lane) => [GUNNER_X, lane.y, 0, GUNNER_TID, true]));
    const posts = things.filter((t) => t.type === POST_ED);
    assert.deepEqual(posts.map((p) => [p.x, p.y]), [[1024, 768]]);
    const starts = things.filter((t) => t.type >= 1 && t.type <= 4);
    assert.equal(starts.length, 4);
    for (const s of starts) assert.equal(laneOf(s), null);
    assert.ok(buildDeathPk3().toString("latin1").includes("decorate.txt"));
  });

test("each gunner fires the volley, then holds", () => {
  const gunner = section(GUNNER, ROCKET);
  assert.ok(gunner.includes(`Actor ${GUNNER} ${GUNNER_ED}`));
  const shot = `TROO F 1 A_SpawnProjectile("${ROCKET}", 32, 0, 0, CMF_AIMDIRECTION)`;
  assert.equal(gunner.split(shot).length - 1, VOLLEY);
  assert.equal(gunner.split(`TROO A ${GAP_TICS - 1}`).length - 1, VOLLEY);
  assert.ok(gunner.includes("TROO A -1"));
});

test("the rocket flies one state and its Death starts with the zero-tic head markers", () => {
  const rocket = section(ROCKET, POST);
  for (const line of ["Projectile", "Speed 20", "Damage 0", "MISL A 1\n    Loop"])
    assert.ok(rocket.includes(line), line);
  const death = rocket.slice(rocket.indexOf("Death:")).split("\n").map((l) => l.trim())
    .filter((l) => l && l !== "Death:" && l !== "}");
  const flags = "SXF_NOCHECKPOSITION | SXF_CLIENTSIDE)";
  const spawn = (cls) => `A_SpawnItemEx("${cls}", 0, 0, 0, 0, 0, 0, 0, ${flags}`;
  assert.deepEqual(death, [...Array(HEADS).fill(`TNT1 A 0 ${spawn(HEAD)}`),
    `MISL B ${DEATH_TICS} ${spawn(TAIL)}`, "Stop"]);
  assert.equal(DEATH_SPRITE, "MISLB");
});

test("the post stops a rocket and stands, and the markers are client-side and lasting", () => {
  const post = section(POST, HEAD);
  for (const line of ["+SOLID", "+SHOOTABLE", "+NODAMAGE", "+NOBLOOD"])
    assert.ok(post.includes(line), line);
  for (const cls of [HEAD, TAIL]) {
    const m = section(cls, cls === HEAD ? TAIL : null);
    for (const line of ["+CLIENTSIDEONLY", "+NOINTERACTION", "TNT1 A 3000"])
      assert.ok(m.includes(line), `${cls} ${line}`);
  }
});

test("a puked script wakes both gunners, and the read follows the last flight", () => {
  assert.deepEqual(SCRIPTS.map((s) => [s.number, s.type]), [[1, SCRIPT.CLOSED]]);
  assert.deepEqual(SCRIPTS[0].code, [PCD.PUSHNUMBER, GUNNER_TID, PCD.LSPEC1,
    SPECIAL.Thing_Activate, PCD.TERMINATE]);
  assert.equal(READ_TICS, 210);
  assert.ok(READ_TICS < DEATH_TICS);
});

test("the configs are legacy, then level 3", () => {
  assert.deepEqual(CONFIGS.map((c) => c.name), ["legacy", "snap3"]);
  assert.deepEqual(CONFIGS.map((c) => c.serverCvars.fua_snap_nolegacy), [0, 3]);
  for (const c of CONFIGS) assert.equal(c.lag, undefined);
});

test("laneOf finds a row's lane by its y, inside the band", () => {
  assert.equal(laneOf({ y: 256 + LANE_BAND - 1 }).name, "wall");
  assert.equal(laneOf({ y: 768 - 10 }).name, "actor");
  assert.equal(laneOf({ y: 256 + LANE_BAND }), null);
});

test("deathCounts counts the standing deaths and the markers by lane, and markers off both", () => {
  const rows = [
    { c: ROCKET, sprite: DEATH_SPRITE, y: 256 }, { c: ROCKET, sprite: "MISLA", y: 256 },
    { c: ROCKET, sprite: DEATH_SPRITE, y: 770 }, { c: ROCKET, sprite: DEATH_SPRITE, y: 512 },
    { c: HEAD, y: 250 }, { c: HEAD, y: 260 }, { c: TAIL, y: 256 }, { c: HEAD, y: 768 },
    { c: TAIL, y: 512 }, { c: POST, y: 768 },
  ];
  assert.deepEqual(deathCounts(rows), {
    lanes: { wall: { deaths: 1, head: 2, tail: 1 }, actor: { deaths: 1, head: 1, tail: 0 } },
    off: 1,
  });
  assert.deepEqual(deathCounts(undefined), {
    lanes: { wall: { deaths: 0, head: 0, tail: 0 }, actor: { deaths: 0, head: 0, tail: 0 } },
    off: 0,
  });
});

const counts = (wall, actor, off = 0) => ({ lanes: { wall, actor }, off });

test("the server faults a lane short of its volley, and any marker", () => {
  const whole = { deaths: VOLLEY, head: 0, tail: 0 };
  assert.deepEqual(serverFaults(counts(whole, whole)), []);
  assert.deepEqual(serverFaults(counts({ deaths: 3, head: 0, tail: 0 },
    { deaths: VOLLEY, head: 2, tail: 1 }, 1)), [
    `the wall lane holds 3 dead ${ROCKET}, not the volley's ${VOLLEY}`,
    "it made 4 markers, which only a client makes",
  ]);
});

test("a client faults head and tail markers off its lanes' deaths, and markers off both", () => {
  const deaths = { wall: 4, actor: 3 };
  assert.deepEqual(clientFaults(counts({ deaths: 4, head: 8, tail: 4 },
    { deaths: 3, head: 6, tail: 3 }), deaths), []);
  assert.deepEqual(clientFaults(counts({ deaths: 4, head: 0, tail: 4 },
    { deaths: 3, head: 0, tail: 0 }, 2), deaths), [
    `the wall lane shows 0 ${HEAD}, not the 8 the zero-tic states of its 4 deaths spawn`,
    `the actor lane shows 0 ${HEAD}, not the 6 the zero-tic states of its 3 deaths spawn`,
    `the actor lane shows 0 ${TAIL}, not the 3 the visible states of its 3 deaths spawn`,
    "2 markers stand off both lanes",
  ]);
});

test("the counts give the server's deaths and each client's head and tail markers", () => {
  assert.equal(countsText({ wall: 4, actor: 4 }, [
    ["the player's client", counts({ head: 8, tail: 4 }, { head: 0, tail: 0 })],
    ["the observer's client", counts({ head: 8, tail: 4 }, { head: 8, tail: 4 })],
  ]), "the server's deaths: wall 4, actor 4; head/tail markers: the player's client wall 8/4, "
    + "actor 0/0; the observer's client wall 8/4, actor 8/4");
});
