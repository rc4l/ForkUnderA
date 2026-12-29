// [Kaori-Chani] The lost-death scenario: its gunner, ball and markers, its configs, the report it
// reads, and the judges of each machine's markers.
import test from "node:test";
import assert from "node:assert/strict";
import { readFileSync } from "node:fs";
import { PCD, SCRIPT } from "../src/acs.mjs";
import { SPECIAL } from "../src/doomnums.mjs";
import { GUNNER, GUNNER_ED, GUNNER_TID, BALL, HEAD, TAIL, HEADS, GUNNER_X, LANE_Y, VOLLEY,
  GAP_TICS, TERMINAL_SPACING, DEATH_TICS, ACK_DELAY, READ_TICS, DECORATE, SCRIPTS, CONFIGS,
  buildLossMap, buildLossPk3, inLane, lossCounts, serverFaults, clientFaults, lossReportOf,
  reportFaults, ROCKETEER, ROCKETEER_ED, ROCKET, TARGET, TARGET_ED, PUFF, SPENT, ROCKET_SPEED,
  RUN_Y, TARGET_X, TARGET_RADIUS, STAY_TICS, ASIDE_TICS, ASIDE, MOVE_SCRIPT, RUN_DAMAGE,
  TARGET_MASS, STOOD_TICS, RUN_DEATH, PUFF_TICS, HIT_X, runCounts, runFaults, PAST_SLACK,
  WAIT_NEAR, endsText }
  from "../scenarios/netdeathloss.mjs";

const section = (from, to) => DECORATE.slice(DECORATE.indexOf(`Actor ${from}`),
  to ? DECORATE.indexOf(`Actor ${to}`) : undefined);
const engine = (rel) => readFileSync(new URL(`../../../src/zandronum/src/${rel}`, import.meta.url),
  "latin1");

test("a dormant gunner faces east along the lane, the starts off it", () => {
  const things = buildLossMap().things;
  const gunners = things.filter((t) => t.type === GUNNER_ED);
  assert.deepEqual(gunners.map((g) => [g.x, g.y, g.angle, g.id, g.dormant]),
    [[GUNNER_X, LANE_Y, 0, GUNNER_TID, true]]);
  const starts = things.filter((t) => t.type >= 1 && t.type <= 4);
  assert.equal(starts.length, 4);
  for (const s of starts) assert.equal(inLane(s), false);
  assert.ok(buildLossPk3().toString("latin1").includes("decorate.txt"));
});

test("the gunner fires the volley, then holds", () => {
  const gunner = section(GUNNER, BALL);
  assert.ok(gunner.includes(`Actor ${GUNNER} ${GUNNER_ED}`));
  const shot = `TROO F 1 A_SpawnProjectile("${BALL}", 32, 0, 0, CMF_AIMDIRECTION)`;
  assert.equal(gunner.split(shot).length - 1, VOLLEY);
  assert.equal(gunner.split(`TROO A ${GAP_TICS - 1}`).length - 1, VOLLEY);
  assert.ok(gunner.includes("TROO A -1"));
});

test("the ball's Death is the head markers' zero-tic states and a visible state too short for a "
  + "second copy", () => {
  const ball = section(BALL, HEAD);
  for (const line of ["Projectile", "Speed 20", "Damage 0", "MISL A 1\n    Loop"])
    assert.ok(ball.includes(line), line);
  const death = ball.slice(ball.indexOf("Death:"));
  assert.equal(death.split(`TNT1 A 0 A_SpawnItemEx("${HEAD}"`).length - 1, HEADS);
  assert.ok(death.includes(`MISL B ${DEATH_TICS} A_SpawnItemEx("${TAIL}"`));
  assert.ok(death.indexOf(`"${TAIL}"`) > death.lastIndexOf(`"${HEAD}"`));
  assert.match(death, /MISL B \d+ [^\n]*\n\s*Stop\s*\}\s*\}\s*$/);
  assert.ok(DEATH_TICS < TERMINAL_SPACING, "the leave lands before the second copy");
});

test("the copies' spacing is the engine's", () => {
  const h = engine("features/net-snapshot/computation/interest_compute.h");
  assert.match(h, new RegExp(`#define SNAPCL_EVENT_TERMINAL_SPACING\\s+${TERMINAL_SPACING}\\b`));
});

test("a marker is a client-side spawn of a client-side class, so no cosmetic event carries it",
  () => {
    for (const cls of [HEAD, TAIL]) {
      const actor = section(cls, cls === HEAD ? TAIL : undefined);
      assert.ok(actor.includes("+CLIENTSIDEONLY"), cls);
      assert.ok(actor.includes("+NOINTERACTION"), cls);
    }
    const spawns = DECORATE.match(/A_SpawnItemEx\([^)]*\)/g);
    assert.equal(spawns.length, HEADS + 2, "the ball's and the rocket's");
    for (const s of spawns) assert.ok(s.includes("SXF_CLIENTSIDE"), s);
  });

test("the script wakes the gunner", () => {
  assert.deepEqual(SCRIPTS.map((s) => s.number), [1, MOVE_SCRIPT]);
  assert.equal(SCRIPTS[0].number, 1);
  assert.equal(SCRIPTS[0].type, SCRIPT.CLOSED);
  assert.ok(SCRIPTS[0].code.includes(SPECIAL.Thing_Activate));
  assert.ok(SCRIPTS[0].code.includes(GUNNER_TID));
  assert.equal(SCRIPTS[0].code.at(-1), PCD.TERMINATE);
});

test("the second lane's rockets meet a target that steps aside and is back for the next", () => {
  const things = buildLossMap().things;
  const at = (type) => things.filter((t) => t.type === type).map((t) => [t.x, t.y]);
  assert.deepEqual(at(ROCKETEER_ED), [[GUNNER_X, RUN_Y]]);
  assert.deepEqual(at(TARGET_ED), [[TARGET_X, RUN_Y]]);
  assert.equal(things.find((t) => t.type === ROCKETEER_ED).id, GUNNER_TID, "woken by one puke");
  assert.ok(section(ROCKET, TARGET).includes("+ROCKETTRAIL"));
  assert.ok(section(ROCKETEER, ROCKET).includes(`A_SpawnProjectile("${ROCKET}"`));
  assert.ok(section(TARGET, PUFF).includes(`ACS_ExecuteAlways(${MOVE_SCRIPT}, 0)`));
  assert.ok(ASIDE > TARGET_RADIUS * 2, "clear of the line of fire");
  assert.ok(STAY_TICS + ASIDE_TICS < GAP_TICS, "back before the next rocket");
  assert.ok(STAY_TICS + PUFF_TICS < RUN_DEATH, "a puff due in the Death with the target gone");
  assert.ok((TARGET_X - GUNNER_X) / ROCKET_SPEED < 70, "within the read");
});

test("a hit tells the target's speed on the frame after, and no new place", () => {
  assert.ok(section(ROCKET, TARGET).includes(`Damage (${RUN_DAMAGE})`));
  // [Kaori-Chani] Stock's push at a kickback of 100, a tic's move and its friction.
  assert.ok(section(TARGET, PUFF).includes(`Mass ${TARGET_MASS}`));
  const push = (RUN_DAMAGE / 8) * (100 / TARGET_MASS);
  assert.equal(Math.round(push), 0, "the whole unit it is told at");
  const told = [push, push * 0.90625].map((v) => Math.round(v * 4) / 4);
  assert.deepEqual(told, [0.5, 0.25], "a change, so the frame after the lost one tells it");
  assert.ok(told[1] * STOOD_TICS > 4 * ROCKET_SPEED, "past where a rocket gets to in the wait");
});

test("a client fails on smoke past the hit, a Death short, or no smoke to read", () => {
  const puffs = Array.from({ length: 24 }, (_, k) => ({ c: PUFF, x: 200 + (20 * k), y: RUN_Y }));
  const spent = Array.from({ length: VOLLEY }, () => ({ c: SPENT, x: HIT_X, y: RUN_Y }));
  const rows = [...puffs, ...spent, { c: PUFF, x: 1400, y: LANE_Y }];
  assert.deepEqual(runCounts(rows), { rockets: 0, spent: VOLLEY, puffs: 24, waiting: 0,
    past: 0, most: 0 });
  assert.deepEqual(runFaults(runCounts(rows)), []);
  const waits = [HIT_X - WAIT_NEAR, HIT_X, HIT_X + PAST_SLACK]
    .map((x) => ({ c: PUFF, x, y: RUN_Y }));
  assert.deepEqual(runFaults(runCounts([...rows, ...waits])),
    ["its rockets made 2 puffs of smoke waiting at the hit"]);
  const on = [...rows, { c: PUFF, x: HIT_X + 60, y: RUN_Y }];
  assert.match(runFaults(runCounts(on)).join(), /^1 puffs of smoke stand past .* 60 units/);
  assert.match(runFaults(runCounts(rows.slice(0, -2))).join(), /3 of the 4 rockets' Deaths/);
  assert.match(runFaults(runCounts(spent)).join(), /only 0 puffs/);
  assert.match(runFaults(runCounts([...rows, { c: ROCKET, x: 500, y: RUN_Y }])).join(),
    /1 rockets/);
  assert.equal(runFaults(runCounts(null)).length, 2);
});

test("the read waits out the volley and its flight, and the ack delay outlasts the death", () => {
  assert.ok(READ_TICS > (VOLLEY - 1) * GAP_TICS + 70);
  assert.ok(ACK_DELAY > DEATH_TICS);
});

test("counts take balls anywhere and markers by the lane", () => {
  const rows = [{ c: BALL, y: 900 }, { c: HEAD, y: LANE_Y }, { c: HEAD, y: LANE_Y + 10 },
    { c: TAIL, y: LANE_Y - 10 }, { c: TAIL, y: 900 }, { c: "Other", y: LANE_Y }];
  assert.deepEqual(lossCounts(rows), { balls: 1, head: 2, tail: 1, off: 1 });
  assert.deepEqual(lossCounts(null), { balls: 0, head: 0, tail: 0, off: 0 });
});

test("the server fails a ball still standing or a marker", () => {
  assert.deepEqual(serverFaults({ balls: 0, head: 0, tail: 0, off: 0 }), []);
  assert.equal(serverFaults({ balls: 1, head: 0, tail: 0, off: 0 }).length, 1);
  assert.match(serverFaults({ balls: 0, head: 1, tail: 0, off: 1 })[0], /2 markers/);
});

test("a client passes with every death's markers and fails on any short or stray", () => {
  const full = { balls: 0, head: HEADS * VOLLEY, tail: VOLLEY, off: 0 };
  assert.deepEqual(clientFaults(full), []);
  assert.match(clientFaults({ ...full, tail: VOLLEY - 1 })[0], new RegExp(`${VOLLEY - 1} ${TAIL}`));
  assert.match(clientFaults({ ...full, head: 0 })[0], new RegExp(`0 ${HEAD}`));
  assert.match(clientFaults({ ...full, off: 2 })[0], /2 markers stand off/);
});

test("the report's drops, cuts and held leaves are read from their lines", () => {
  const text = "[snap] event deaths: 8 sent, 0 spaced copies, 0 EXPIRED unsent | at their entity's "
    + "leave, deaths dropped: 0 NEVER SENT, 2 with later copies cut | leaves held for copies 6 "
    + "(42 frames), ids kept 4\n[snap] refresh: 1.0 Hz | inject ackdelay 4, loss 0% (0 dropped), "
    + "holdback 0% (0 held), deathloss 1 (8 dropped)\n[snap] ended actors: 5 last records kept, "
    + "1 dropped untold, at most 2 at once\n";
  assert.deepEqual(lossReportOf(text), { dropped: 8, neverSent: 0, cut: 2, held: 6,
    ends: 5, untold: 1 });
  assert.deepEqual(lossReportOf(text.replace(/ \| leaves held[^\n]*/, "")),
    { dropped: 8, neverSent: 0, cut: 2, held: null, ends: 5, untold: 1 });
  assert.deepEqual(lossReportOf(""), { dropped: null, neverSent: null, cut: null, held: null,
    ends: null, untold: null });
  assert.equal(endsText(lossReportOf(text)), "5 last records kept, 1 of them dropped with a client "
    + "untold");
  assert.equal(endsText(lossReportOf("")), "no last records reported");
});

test("the report fails a volley whose loss, or leave with copies to go, went untested", () => {
  const ok = { dropped: VOLLEY * 2, neverSent: 0 };
  assert.deepEqual(reportFaults({ ...ok, cut: VOLLEY * 2, held: null }), []);
  assert.deepEqual(reportFaults({ ...ok, cut: 0, held: VOLLEY * 2 }), []);
  assert.deepEqual(reportFaults({ ...ok, cut: 1, held: VOLLEY - 1 }), []);
  assert.match(reportFaults({ ...ok, dropped: 0, cut: VOLLEY, held: 0 })[0], /no first copy/);
  assert.match(reportFaults({ ...ok, cut: 1, held: 1 })[0], /2 deaths reached .* went untested/);
  assert.match(reportFaults({ ...ok, cut: null, held: null })[0], /no event deaths line's/);
  assert.match(reportFaults({ ...ok, neverSent: 1, cut: VOLLEY, held: 0 })[0], /never sent/);
  assert.equal(reportFaults({ dropped: null, neverSent: null, cut: null, held: null }).length, 2);
});

test("level 3 is the config", () => {
  assert.deepEqual(CONFIGS.map((c) => [c.name, c.serverCvars.fua_snap, c.serverCvars
    .fua_snap_nolegacy]), [["snap3", 1, 3]]);
  for (const c of CONFIGS) assert.deepEqual([c.players, c.observers], [1, 1]);
});
