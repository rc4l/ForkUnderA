import { test } from "node:test";
import assert from "node:assert/strict";
import { CONFIGS, CROUCHED_EYE, DECORATE, EYE, SHOTS, STAND, WALL, buildNetAccurateAimPk3, judgeEnds } from "../scenarios/netaccurateaim.mjs";
import { readPk3 } from "../src/udmf.mjs";

const rows = (under, side = 0) => Object.entries(SHOTS).map(([c, { height = 0 }]) => ({ c, x: WALL - 4, y: STAND.y + side, z: EYE - under - height / 2 }));
const set = (server, player = server, observer = server) => ({ server, clients: [{ role: "player", rows: player }, { role: "observer", rows: observer }] });

test("the pk3 holds the map and a gun firing every shot judged", () => {
  assert.ok(readPk3(buildNetAccurateAimPk3()).some((f) => f.name === "maps/MAP01.wad"));
  for (const cls of Object.keys(SHOTS)) assert.ok(DECORATE.slice(DECORATE.indexOf("ZXNetAimGun")).includes(`"${cls}"`), cls);
  assert.deepEqual(CONFIGS.map((c) => c.serverCvars.fua_snap_nolegacy), [3, 3, 3, 3]);
});

test("shots on the point pass with the setting on, and ones off it with it off", () => {
  assert.deepEqual(judgeEnds(set(rows(0.3)), true), []);
  assert.deepEqual(judgeEnds(set(rows(5)), false), []);
  assert.deepEqual(judgeEnds(set(rows(EYE - CROUCHED_EYE)), true, CROUCHED_EYE), []);
  assert.equal(judgeEnds(set(rows(5)), true).length, 3);
  assert.deepEqual(judgeEnds(set(rows(0, 10)), false), []);
  assert.equal(judgeEnds(set(rows(0)), false).length, 3);
  assert.equal(judgeEnds(set(rows(0, 10)), true).length, 3);
});

test("a client's own puff at the old height, a missing copy and a doubled shot are each named", () => {
  assert.match(judgeEnds(set(rows(0), [...rows(0), rows(5)[0]]), true).join(), /the player's ZXNetAimPuff ends/);
  assert.match(judgeEnds(set(rows(0), rows(0), rows(0).slice(1)), true).join(), /the observer has no ZXNetAimPuff/);
  assert.match(judgeEnds(set([...rows(0), rows(0)[2]]), true).join(), /the server has 2 ZXNetAimShot, not 1/);
});
