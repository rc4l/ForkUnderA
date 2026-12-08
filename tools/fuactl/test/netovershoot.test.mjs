// [Kaori-Chani] The overshoot scenario: its gunner, missile and barrel, its lagged configs, and the
// judge of how far past the barrel a machine's missile reached.
import test from "node:test";
import assert from "node:assert/strict";
import { PCD, SCRIPT } from "../src/acs.mjs";
import { SPECIAL } from "../src/doomnums.mjs";
import { GUNNER, GUNNER_ED, GUNNER_TID, ROCKET, BARREL, BARREL_ED, ROCKET_RADIUS, BARREL_RADIUS,
  GUNNER_SPOT, BARREL_SPOT, NEAR_EDGE, LIMIT, APPROACH, LAG, DECORATE, SCRIPTS, CONFIGS,
  buildOvershootMap, buildOvershootPk3, frontOf, furthest, overshootFaults, frontsText }
  from "../scenarios/netovershoot.mjs";

test("the gunner faces the barrel along one line, the starts off it", () => {
  const things = buildOvershootMap().things;
  const [gunner] = things.filter((t) => t.type === GUNNER_ED);
  assert.deepEqual([gunner.x, gunner.y, gunner.angle, gunner.id, gunner.dormant],
    [...GUNNER_SPOT, 0, GUNNER_TID, true]);
  const [barrel] = things.filter((t) => t.type === BARREL_ED);
  assert.deepEqual([barrel.x, barrel.y], BARREL_SPOT);
  assert.equal(GUNNER_SPOT[1], BARREL_SPOT[1]);
  const starts = things.filter((t) => t.type >= 1 && t.type <= 4);
  assert.equal(starts.length, 4);
  for (const s of starts) assert.ok(Math.abs(s.y - BARREL_SPOT[1]) > 128);
  assert.ok(buildOvershootPk3().toString("latin1").includes("decorate.txt"));
});

test("the missile flies at 50 and does no damage, and the barrel stops it", () => {
  assert.ok(DECORATE.includes(`Actor ${GUNNER} ${GUNNER_ED}`));
  assert.ok(DECORATE.includes(`A_SpawnProjectile("${ROCKET}", 32, 0, 0, CMF_AIMDIRECTION)`));
  const rocket = DECORATE.slice(DECORATE.indexOf(`Actor ${ROCKET}`),
    DECORATE.indexOf(`Actor ${BARREL}`));
  for (const line of ["Projectile", `Radius ${ROCKET_RADIUS}`, "Speed 50", "Damage 0"])
    assert.ok(rocket.includes(line), line);
  const barrel = DECORATE.slice(DECORATE.indexOf(`Actor ${BARREL}`));
  for (const line of [`Radius ${BARREL_RADIUS}`, "+SOLID", "+SHOOTABLE", "+NODAMAGE"])
    assert.ok(barrel.includes(line), line);
  assert.equal(NEAR_EDGE, BARREL_SPOT[0] - BARREL_RADIUS);
});

test("a puked script wakes the gunner", () => {
  assert.deepEqual(SCRIPTS.map((s) => [s.number, s.type]), [[1, SCRIPT.CLOSED]]);
  assert.deepEqual(SCRIPTS[0].code, [PCD.PUSHNUMBER, GUNNER_TID, PCD.LSPEC1,
    SPECIAL.Thing_Activate, PCD.TERMINATE]);
});

test("the configs are legacy, then level 3, each client at 150 ms", () => {
  assert.deepEqual(CONFIGS.map((c) => c.name), ["legacy", "snap3"]);
  assert.deepEqual(CONFIGS.map((c) => c.serverCvars.fua_snap_nolegacy), [0, 3]);
  for (const c of CONFIGS) assert.equal(c.lag, LAG);
  assert.equal(LAG, "150,150");
});

test("a read's front is the missile's centre plus its radius", () => {
  assert.equal(frontOf([{ c: BARREL, x: 1024 }, { c: ROCKET, x: 990 }]), 990 + ROCKET_RADIUS);
  assert.equal(frontOf([{ c: BARREL, x: 1024 }]), null);
  assert.equal(frontOf(undefined), null);
});

test("furthest takes the flight's furthest front and counts the reads that held it", () => {
  const reads = [[], [{ c: ROCKET, x: 900 }], [{ c: ROCKET, x: 1050 }], [{ c: ROCKET, x: 1003 }]];
  assert.deepEqual(furthest(reads), { front: 1050 + ROCKET_RADIUS, seen: 3 });
  assert.deepEqual(furthest([[], []]), { front: null, seen: 0 });
});

test("a machine faults a front past the limit, and a flight that never came", () => {
  assert.deepEqual(overshootFaults({ front: NEAR_EDGE, seen: 20 }, 70), []);
  assert.deepEqual(overshootFaults({ front: NEAR_EDGE + LIMIT, seen: 20 }, 70), []);
  assert.deepEqual(overshootFaults({ front: NEAR_EDGE + 55, seen: 20 }, 70),
    [`${ROCKET} reached 55.0 units past the barrel's near edge, over the ${LIMIT} allowed `
      + "(20 reads held it)"]);
  assert.deepEqual(overshootFaults({ front: null, seen: 0 }, 70),
    [`it never showed ${ROCKET} in 70 tics`]);
  assert.deepEqual(overshootFaults({ front: NEAR_EDGE - APPROACH - 1, seen: 5 }, 70),
    [`${ROCKET}'s front came no nearer than ${(APPROACH + 1).toFixed(1)} units short of the `
      + "barrel"]);
});

test("the PASS line gives each machine's furthest front past the edge, short as negative", () => {
  assert.equal(frontsText([["the server", { front: NEAR_EDGE - 5 }],
    ["the player's client", { front: NEAR_EDGE + 0.25 }]]),
  "the server -5.0, the player's client 0.3");
});
