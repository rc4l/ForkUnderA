// [Kaori-Chani] The obituary scenario: its dormant killer and the script that wakes it, its
// configs, and the judges of a client's obituary and the dead player's view.
import test from "node:test";
import assert from "node:assert/strict";
import { PCD } from "../src/acs.mjs";
import { SPECIAL } from "../src/doomnums.mjs";
import { KILLER, KILLER_ED, KILLER_TID, OBITUARY, PLAYER_SPOT, KILLER_SPOT, DECORATE, SCRIPTS,
  CONFIGS, buildObituaryMap, buildObituaryPk3, bearing, bearingGap, deathLines, obituaryFaults,
  viewFaults } from "../scenarios/netobituary.mjs";

test("a dormant killer behind the player, woken by Thing_Activate, with its own obituary", () => {
  const things = buildObituaryMap().things;
  const killer = things.find((t) => t.type === KILLER_ED);
  assert.ok(killer.dormant && killer.id === KILLER_TID);
  assert.deepEqual([killer.x, killer.y], KILLER_SPOT);
  const start = things.find((t) => t.type === 1);
  assert.deepEqual([start.x, start.y, start.angle], [...PLAYER_SPOT, 0]);
  assert.equal(bearingGap(start.angle, bearing(PLAYER_SPOT, KILLER_SPOT)), 180);
  const [wake] = SCRIPTS.map((s) => s.code);
  assert.ok(wake.every((w) => Number.isInteger(w)));
  assert.deepEqual(wake, [PCD.PUSHNUMBER, KILLER_TID, PCD.LSPEC1, SPECIAL.Thing_Activate,
    PCD.TERMINATE]);
  assert.ok(DECORATE.includes(`Obituary "%o ${OBITUARY}"`));
  assert.ok(DECORATE.includes("+LOOKALLAROUND") && DECORATE.includes("A_Look\n"));
  assert.ok(buildObituaryPk3().toString("latin1").includes(`Actor ${KILLER} ${KILLER_ED}`));
});

test("the configs are legacy, then levels 2 and 3", () => {
  assert.deepEqual(CONFIGS.map((c) => c.name), ["legacy", "snap", "snap3"]);
  assert.deepEqual(CONFIGS.map((c) => c.serverCvars.fua_snap_nolegacy), [0, 2, 3]);
  for (const c of CONFIGS) assert.deepEqual([c.players, c.observers], [1, 1]);
});

test("bearings and the gap between them wrap at 360", () => {
  assert.equal(bearing([0, 0], [-1, 0]), 180);
  assert.equal(bearing([0, 0], [0, -1]), 270);
  assert.equal(bearingGap(359, 1), 2);
  assert.equal(bearingGap(10, 190), 180);
});

test("obituaryFaults wants the killer's obituary, not the generic death or none", () => {
  const log = `Requesting snapshot...\nPlayer ${OBITUARY}\n`;
  assert.deepEqual(deathLines(log), [`Player ${OBITUARY}`]);
  assert.deepEqual(obituaryFaults(deathLines(log)), []);
  assert.deepEqual(obituaryFaults(deathLines("Player died.\n")),
    ["printed \"Player died.\", not the killer's obituary"]);
  assert.deepEqual(obituaryFaults([]), ["printed no obituary"]);
});

test("viewFaults wants a dead player turned from away to within 5 degrees of the killer", () => {
  const at = [1000, 256], killer = KILLER_SPOT;
  assert.deepEqual(viewFaults({ health: -900, before: 0, yaw: 178, at, killer }), []);
  assert.deepEqual(viewFaults({ health: -900, before: 0, yaw: 0, at, killer }),
    [`the dead view sits 180.0 degrees off the ${KILLER}, at yaw 0.0`]);
  assert.deepEqual(viewFaults({ health: 100, before: 0, yaw: 0, at, killer }),
    ["the player was not killed (health 100)"]);
  assert.deepEqual(viewFaults({ health: -900, before: 170, yaw: 180, at, killer }),
    [`the view faced the ${KILLER} before the wake (yaw 170.0)`]);
  assert.deepEqual(viewFaults({ health: -900, before: 0, yaw: 180, at, killer: null }),
    [`the server lists no ${KILLER}`]);
});
