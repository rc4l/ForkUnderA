// [Kaori-Chani] The loops-at-the-join scenario: its two ambient sounds and the spot beside the far
// one, the three scripts, its configs, and the judge of a client's channels for each loop.
import test from "node:test";
import assert from "node:assert/strict";
import { PCD, SCRIPT } from "../src/acs.mjs";
import { SPECIAL, THING } from "../src/doomnums.mjs";
import { HUM, DRONE, SNDINFO, DRONE_TID, SPOT_TID, PLAYER_TID, HUM_SPOT, DRONE_SPOT, MOVE_SPOT,
  SCRIPTS, CONFIGS, buildJoinMap, buildJoinPk3, playing, loopFault }
  from "../scenarios/netambientjoin.mjs";

test("the hum plays from the start, the drone is dormant and far, a spot beside it", () => {
  const things = buildJoinMap().things;
  const ambients = things.filter((t) => t.type === THING.AmbientSound);
  assert.deepEqual(ambients.map((a) => [a.x, a.y, a.id, a.arg0, a.dormant]),
    [[...HUM_SPOT, undefined, 1, undefined], [...DRONE_SPOT, DRONE_TID, 2, true]]);
  const [spot] = things.filter((t) => t.type === THING.MapSpot);
  assert.deepEqual([spot.x, spot.y, spot.id], [...MOVE_SPOT, SPOT_TID]);
  assert.ok(DRONE_SPOT[0] - 160 > 2 * 1200, "the drone is twice the default rolloff away");
  assert.ok(SNDINFO.includes(`$ambient 1 ${HUM} point continuous 1.0\n`));
  assert.ok(SNDINFO.includes(`$ambient 2 ${DRONE} point continuous 1.0\n`));
  const text = buildJoinPk3().toString("latin1");
  assert.ok(text.includes("sounds/zxhum.wav") && text.includes("sounds/zxdrone.wav"));
});

test("an ENTER script tids the player, then the drone goes on and the player moves to it", () => {
  assert.deepEqual(SCRIPTS.map((s) => s.type), [SCRIPT.ENTER, SCRIPT.CLOSED, SCRIPT.CLOSED]);
  const [enter, on, move] = SCRIPTS.map((s) => s.code);
  for (const code of [enter, on, move]) assert.ok(code.every(Number.isInteger));
  assert.deepEqual(enter, [PCD.PUSHNUMBER, 0, PCD.PUSHNUMBER, PLAYER_TID, PCD.LSPEC1 + 1,
    SPECIAL.Thing_ChangeTID, PCD.TERMINATE]);
  assert.deepEqual(on, [PCD.PUSHNUMBER, DRONE_TID, PCD.LSPEC1, SPECIAL.Thing_Activate,
    PCD.TERMINATE]);
  assert.deepEqual(move, [PCD.PUSHNUMBER, PLAYER_TID, PCD.PUSHNUMBER, SPOT_TID, PCD.PUSHNUMBER, 1,
    PCD.LSPEC1 + 2, SPECIAL.Thing_Move, PCD.TERMINATE]);
});

test("the configs are legacy, then level 3", () => {
  assert.deepEqual(CONFIGS.map((c) => c.name), ["legacy", "snap3"]);
  assert.deepEqual(CONFIGS.map((c) => c.serverCvars.fua_snap_nolegacy), [0, 3]);
});

test("playing counts one sound's channels, and loopFault wants exactly one", () => {
  const text = `${HUM} at (320.0, 256.0, 0.0), channel 1, flags 0x40\n`
    + `${DRONE} at (3392.0, 256.0, 0.0), channel 1, flags 0x40\n2 sounds playing\n`;
  assert.equal(playing(text, HUM), 1);
  assert.equal(playing(text, DRONE), 1);
  assert.equal(playing("0 sounds playing\n", HUM), 0);
  assert.deepEqual(loopFault("x", HUM, 1), []);
  assert.deepEqual(loopFault("x", HUM, 0), [`x: ${HUM} plays on 0 channel(s), not 1`]);
  assert.deepEqual(loopFault("x", DRONE, 2), [`x: ${DRONE} plays on 2 channel(s), not 1`]);
});
