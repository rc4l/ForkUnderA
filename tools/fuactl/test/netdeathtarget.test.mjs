// [Kaori-Chani] The death-target scenario: its gunner, rocket, post and shot, its lagged configs,
// and the judge of each client's shots against the server's deaths and the gunner's bearing.
import test from "node:test";
import assert from "node:assert/strict";
import { PCD, SCRIPT } from "../src/acs.mjs";
import { SPECIAL } from "../src/doomnums.mjs";
import { GUNNER, GUNNER_ED, GUNNER_TID, ROCKET, POST, POST_ED, SHOT, ROCKET_RADIUS, POST_RADIUS,
  SPEED, GUNNER_SPOT, SIDE, POST_SPOT, DEATH_SPOT, SHOT_SPEED, VOLLEY, GAP_TICS, DEATH_TICS,
  DEATH_SPRITE, READ_TICS, AIM_TOLERANCE, LAG, DECORATE, SCRIPTS, CONFIGS, buildTargetMap,
  buildTargetPk3, aimOff, deathOf, aimCounts, serverFaults, clientFaults, countsText }
  from "../scenarios/netdeathtarget.mjs";

const section = (from, to) => DECORATE.slice(DECORATE.indexOf(`Actor ${from}`),
  to ? DECORATE.indexOf(`Actor ${to}`) : undefined);

test("the dormant gunner faces east, the post on its right-hand line, the starts well off it",
  () => {
    const things = buildTargetMap().things;
    const [gunner] = things.filter((t) => t.type === GUNNER_ED);
    assert.deepEqual([gunner.x, gunner.y, gunner.angle, gunner.id, gunner.dormant],
      [...GUNNER_SPOT, 0, GUNNER_TID, true]);
    const [post] = things.filter((t) => t.type === POST_ED);
    assert.deepEqual([post.x, post.y], POST_SPOT);
    assert.equal(POST_SPOT[1], GUNNER_SPOT[1] - SIDE);
    const starts = things.filter((t) => t.type >= 1 && t.type <= 4);
    assert.equal(starts.length, 4);
    for (const s of starts) assert.ok(s.y - GUNNER_SPOT[1] > 256);
    assert.ok(buildTargetPk3().toString("latin1").includes("decorate.txt"));
  });

test("the rocket hits the post a few tics out, where the gunner bears 135 degrees", () => {
  const flight = DEATH_SPOT[0] - GUNNER_SPOT[0];
  assert.ok(flight / SPEED <= 6, `${flight / SPEED} tics`);
  assert.deepEqual(DEATH_SPOT, [176, 208]);
  assert.equal(aimOff(135, DEATH_SPOT), 0);
  assert.equal(aimOff(0, DEATH_SPOT), 135);
});

test("the gunner fires its volley offset to its right, then holds", () => {
  const gunner = section(GUNNER, ROCKET);
  const shot = `TROO F 1 A_SpawnProjectile("${ROCKET}", 32, ${SIDE}, 0, CMF_AIMDIRECTION)`;
  assert.equal(gunner.split(shot).length - 1, VOLLEY);
  assert.equal(gunner.split(`TROO A ${GAP_TICS - 1}`).length - 1, VOLLEY);
  assert.ok(gunner.includes("TROO A -1"));
});

test("the rocket's Death aims a shot at its target, a client-side shot that flies a tic", () => {
  const rocket = section(ROCKET, POST);
  for (const line of ["Projectile", `Speed ${SPEED}`, "Damage 0", "MISL A 1\n    Loop",
    `MISL B ${DEATH_TICS} A_SpawnProjectile("${SHOT}", 0, 0, 0, 0)`])
    assert.ok(rocket.includes(line), line);
  assert.equal(DEATH_SPRITE, "MISLB");
  const post = section(POST, SHOT);
  for (const line of ["+SOLID", "+SHOOTABLE", "+NODAMAGE", "+NOBLOOD"])
    assert.ok(post.includes(line), line);
  const shot = section(SHOT);
  for (const line of ["+CLIENTSIDEONLY", "+NOINTERACTION", "+MISSILE", "+NOCLIP",
    `Speed ${SHOT_SPEED}`, "Spawn:\n    TNT1 A 0\n    TNT1 A 3000 A_Stop\n    Stop"])
    assert.ok(shot.includes(line), line);
  assert.ok(SHOT_SPEED > 0);
});

test("a puked script wakes the gunner, and the read stands inside the deaths", () => {
  assert.deepEqual(SCRIPTS.map((s) => [s.number, s.type]), [[1, SCRIPT.CLOSED]]);
  assert.deepEqual(SCRIPTS[0].code, [PCD.PUSHNUMBER, GUNNER_TID, PCD.LSPEC1,
    SPECIAL.Thing_Activate, PCD.TERMINATE]);
  assert.equal(READ_TICS, 140);
  assert.ok(READ_TICS < DEATH_TICS);
});

test("the configs are legacy, then level 3, each client at 200 ms", () => {
  assert.deepEqual(CONFIGS.map((c) => c.name), ["legacy", "snap3"]);
  assert.deepEqual(CONFIGS.map((c) => c.serverCvars.fua_snap_nolegacy), [0, 3]);
  for (const c of CONFIGS) assert.equal(c.lag, LAG);
  assert.equal(LAG, "200,200");
});

test("aimOff measures an angle against the bearing to the gunner, across north", () => {
  assert.equal(aimOff(180, [GUNNER_SPOT[0] + 100, GUNNER_SPOT[1]]), 0);
  assert.equal(aimOff(355, [GUNNER_SPOT[0] - 100, GUNNER_SPOT[1]]), 5);
  assert.equal(aimOff(5, [GUNNER_SPOT[0] - 100, GUNNER_SPOT[1]]), 5);
  assert.equal(aimOff(270, [GUNNER_SPOT[0], GUNNER_SPOT[1] - 100]), 180);
});

test("a shot's death is its machine's nearest, or the geometry's for none", () => {
  const deaths = [{ x: 300, y: 208 }, { x: 170, y: 210 }];
  assert.deepEqual(deathOf({ x: 166, y: 214 }, deaths), [170, 210]);
  assert.deepEqual(deathOf({ x: 166, y: 214 }, []), DEATH_SPOT);
});

test("aimCounts counts the standing deaths and the shots aimed at the gunner and elsewhere", () => {
  const rows = [
    { c: ROCKET, sprite: DEATH_SPRITE, x: 176, y: 208 }, { c: ROCKET, sprite: "MISLA", x: 0, y: 0 },
    { c: SHOT, x: 172, y: 212, angle: 135 + AIM_TOLERANCE }, { c: SHOT, x: 172, y: 212, angle: 0 },
    { c: SHOT, x: 0, y: 0, angle: 160 }, { c: POST },
  ];
  assert.deepEqual(aimCounts(rows), { deaths: 1, aimed: 1, off: 2, worst: 135 });
  assert.deepEqual(aimCounts(undefined), { deaths: 0, aimed: 0, off: 0, worst: null });
});

test("the server faults a volley short of the post, and any shot", () => {
  assert.deepEqual(serverFaults({ deaths: VOLLEY, aimed: 0, off: 0 }), []);
  assert.deepEqual(serverFaults({ deaths: 3, aimed: 1, off: 1 }), [
    `it holds 3 dead ${ROCKET}, not the volley's ${VOLLEY}`,
    `it made 2 ${SHOT}, which only a client makes`,
  ]);
});

test("a client faults aimed shots other than one a death, and shots aimed elsewhere", () => {
  assert.deepEqual(clientFaults({ aimed: 4, off: 0, worst: null }, 4), []);
  assert.deepEqual(clientFaults({ aimed: 0, off: 3, worst: 135 }, 4), [
    `it shows 0 ${SHOT} aimed at the gunner, not one for each of the server's 4 deaths`,
    `3 ${SHOT} aim elsewhere, up to 135.0 degrees off the gunner`,
  ]);
});

test("the counts give the server's deaths and each client's aimed and other shots", () => {
  assert.equal(countsText(4, [["the player's client", { aimed: 4, off: 0 }],
    ["the observer's client", { aimed: 0, off: 0 }]]),
  `the server's deaths: 4; ${SHOT} aimed at the gunner/elsewhere: the player's client 4/0, `
    + "the observer's client 0/0");
});
