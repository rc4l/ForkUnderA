// [Doruk-Aksoy] The DECORATE view-angles scenario: its actors, its map and its judges' readings.
import { test } from "node:test";
import assert from "node:assert/strict";
import { PICKUP, FIRE, MARK, DECORATE, buildMap, buildViewScenarioPk3, fold, viewFaults, rowFaults, markFaults } from "../scenarios/decorateview.mjs";

test("the pickup and the fire each set all three view angles", () => {
  for (const v of [PICKUP, FIRE]) for (const a of [`A_SetViewAngle(${v.yaw})`, `A_SetViewPitch(${v.pitch})`, `A_SetViewRoll(${v.roll})`]) assert.ok(DECORATE.includes(a), a);
  assert.match(DECORATE, /actor ZxViewItem : CustomInventory/);
  assert.match(DECORATE, /actor ZxViewGun : Weapon/);
});

test("the mark rests in a label laid out before its spawn states, so a joiner is not counted as spawning", () => {
  const mark = DECORATE.slice(DECORATE.indexOf(`actor ${MARK.cls}`));
  assert.ok(mark.indexOf("\tHeld:") < mark.indexOf("\tSpawn:"));
  assert.match(mark, new RegExp(`A_SpriteOffset\\(${MARK.sox}, ${MARK.soy}\\)[\\s\\S]*A_SetViewRoll\\(${MARK.vroll}\\)\\n\\t\\tGoto Held`));
});

test("the map has the player starts and the mark's spot, and the pk3 an open script", () => {
  const things = buildMap().things;
  assert.ok(things.some((t) => t.type === 1) && things.some((t) => t.type === 9001 && t.id === 1));
  const text = buildViewScenarioPk3().toString("latin1");
  for (const name of ["maps/MAP01.wad", "decorate.txt", "BEHAVIOR"]) assert.ok(text.includes(name), name);
});

test("fold brings an angle into -180..180", () => {
  assert.deepEqual([fold(0), fold(190), fold(-190), fold(360), fold(-10)], [0, -170, 170, 0, -10]);
});

test("viewFaults judges a view against the body it is drawn from", () => {
  const body = { yaw: 90, pitch: 5, roll: 0 };
  assert.deepEqual(viewFaults("p", { yaw: 120, pitch: -5, roll: 20 }, body, PICKUP), []);
  assert.deepEqual(viewFaults("p", { yaw: 90, pitch: -5, roll: 380 }, body, PICKUP), ["p's view turned yaw 0.00, not 30"]);
});

test("rowFaults and markFaults read world.actors' rows", () => {
  assert.deepEqual(rowFaults("s", { vyaw: 15, vpitch: 8, vroll: 348 }, FIRE), []);
  assert.deepEqual(rowFaults("s", undefined, FIRE), ["s lists no body for player 0"]);
  assert.deepEqual(rowFaults("s", { vyaw: 15, vpitch: 0, vroll: 348 }, FIRE), ["s lists vpitch 0, not 8"]);
  assert.deepEqual(markFaults("c", { sox: 5, soy: 7, vroll: 33 }), []);
  assert.deepEqual(markFaults("c", undefined), [`c lists no ${MARK.cls}`]);
  assert.match(markFaults("c", { sox: 5, soy: 7 })[0], /view roll undefined, not 5, 7 and 33/);
});
