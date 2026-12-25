import { test } from "node:test";
import assert from "node:assert/strict";
import { judgeActorData, judgeDecorateWrites, buildAcsActorDataPk3, FN, MAX_KEYS, DECO_VALUE, CLIENT_VALUE, GUN_VALUE, FALLBACK } from "../scenarios/acsactordata.mjs";
import { refOf } from "../scenarios/acshandles.mjs";

const WARN = 'fua_SetActorData: a ExplosiveBarrel already carries 64 keys, so "k64" was not set.';
// [Doruk-Aksoy] Scripts see handles negated, as actor references.
const FRIEND = refOf(2), REMOVED = refOf(2), SPAWNED = refOf(2, 1);
const good = {
  d1: `${WARN}\nd1 1 3 3 1 -9 0 1 4 1 ${FRIEND} ${FRIEND} 0 0 ${MAX_KEYS} 0 1 9 5 0`,
  d2: `d2 -1 ${REMOVED} ${SPAWNED} 0`,
  d3: `d3 4 0 0 0 ${DECO_VALUE}`,
  d6: `d6 ${DECO_VALUE} 1`,
  d7: `d7 ${DECO_VALUE} ${CLIENT_VALUE} ${GUN_VALUE}`,
};

test("the run passes with every step's answer and names each wrong one", () => {
  assert.deepEqual(judgeActorData(good), []);
  assert.match(judgeActorData({ ...good, d1: good.d1.replace(WARN, "") }).join(), /warned 0 times/);
  assert.match(judgeActorData({ ...good, d1: `${WARN}\n${WARN}\n${good.d1.split("\n")[1]}` }).join(), /warned 2 times/);
  assert.match(judgeActorData({ ...good, d2: `d2 -1 ${REMOVED} ${SPAWNED} 1` }).join(), /has its values: 1/);
  assert.match(judgeActorData({ ...good, d3: `d3 0 0 0 0 ${DECO_VALUE}` }).join(), /after a savegame the value read 0/);
  assert.match(judgeActorData({ ...good, d3: `d3 4 0 0 0 ${FALLBACK}` }).join(), /DECORATE's key read -7/);
  assert.match(judgeActorData({ ...good, d3: "" }).join(), /script d3 logged nothing/);
  assert.match(judgeActorData({ ...good, d6: `d6 ${DECO_VALUE} ${FALLBACK}` }).join(), /ACS read DECORATE's keys as 21 and -7/);
  assert.match(judgeActorData({ ...good, d7: `d7 ${DECO_VALUE} ${CLIENT_VALUE} ${FALLBACK}` }).join(), /offline read the gun's key as -7, not 5/);
});

test("each side reads DECORATE's writes only where they run", () => {
  assert.deepEqual(judgeDecorateWrites([DECO_VALUE, FALLBACK, GUN_VALUE], "server"), []);
  assert.deepEqual(judgeDecorateWrites([FALLBACK, CLIENT_VALUE, GUN_VALUE], "player"), []);
  assert.deepEqual(judgeDecorateWrites([FALLBACK, CLIENT_VALUE, GUN_VALUE], "observer"), []);
  assert.match(judgeDecorateWrites([FALLBACK, CLIENT_VALUE, FALLBACK], "observer").join(), /observer read the gun's key as -7, not 5/);
  assert.match(judgeDecorateWrites([DECO_VALUE, CLIENT_VALUE, GUN_VALUE], "player").join(), /player read the probe's key as 21, not -7/);
  assert.match(judgeDecorateWrites([], "server").join(), /server read the probe's key as undefined/);
});

test("the store's functions keep their numbers and the pk3 holds the map and the probes' DECORATE", () => {
  assert.deepEqual([FN.SetActorData, FN.GetActorData, FN.HasActorData, FN.ClearActorData], [24032, 24033, 24034, 24035]);
  const text = buildAcsActorDataPk3().toString("latin1");
  assert.ok(text.includes("maps/MAP01.wad"));
  assert.ok(text.includes("decorate.txt"));
});
