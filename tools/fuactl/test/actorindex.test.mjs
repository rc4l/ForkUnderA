import { test } from "node:test";
import assert from "node:assert/strict";
import { judgeActorIndex, buildActorIndexPk3, SCRIPTS, FN, FQ_INDEX, MAPINFO } from "../scenarios/actorindex.mjs";
import { refOf } from "../scenarios/acshandles.mjs";
import { PCD } from "../src/acs.mjs";

const A = refOf(1), B = refOf(2), P = refOf(3), H = refOf(4);
const warning = "fua_SetActorIndex: an index runs from 1 to 1048575, so 1048576 was not given.";
const x1 = (over = {}) => {
  const v = [1, 3, 3, A, A, 1, 0, 3, B, B, 1, 1, 0, 0, 9, 1, 77, P, P, 2, 1, 0, 0];
  for (const [i, value] of Object.entries(over)) v[i] = value;
  return `${warning}\nx1 ${v.join(" ")}`;
};
const x2 = `x2 9 3 ${A} ${A} ${B} ${B} 77 0`;
const good = { x1: x1(), x2saved: x2, x3: `x3 0 0 77 ${P} ${P} 1 ${H} ${H}`, x2hub: x2, x4: "x4 0 0 77 0" };

test("the run passes with every step's answer and names each wrong one", () => {
  assert.deepEqual(judgeActorIndex(good), []);
  assert.match(judgeActorIndex({ ...good, x1: x1({ 1: 0 }) }).join(), /giving barrel 5 index 3 gave 1, ActorIndex 0/);
  assert.match(judgeActorIndex({ ...good, x1: x1({ 6: 3 }) }).join(), /barrel 6 taking index 3 gave 1, left barrel 5 at 3/);
  assert.match(judgeActorIndex({ ...good, x1: x1({ 12: 1 }) }).join(), /1048576 and -1 gave 1 0/);
  assert.match(judgeActorIndex({ ...good, x1: x1({ 17: 0 }) }).join(), /the player's index 77 gave 1, read 77, holder 0/);
  assert.match(judgeActorIndex({ ...good, x1: x1({ 19: 3 }) }).join(), /FQ_INDEX 9..10 found 3/);
  assert.match(judgeActorIndex({ ...good, x1: x1({ 21: A }) }).join(), /a removed barrel's index 10 is held by/);
  assert.match(judgeActorIndex({ ...good, x1: `${warning}\n${x1()}` }).join(), /printed 2 warnings, not 1/);
  assert.match(judgeActorIndex({ ...good, x2saved: `x2 0 3 0 ${A} ${B} ${B} 77 0` }).join(), /after a savegame MAP01 read indices 0 3/);
  assert.match(judgeActorIndex({ ...good, x2hub: `x2 9 3 ${A} ${A} ${B} ${B} 0 0` }).join(), /after the hub's round trip MAP01 read .* the player's 0/);
  assert.match(judgeActorIndex({ ...good, x3: `x3 ${A} 9 77 ${P} ${P} 1 ${H} ${H}` }).join(), /on MAP02 index 9's holder was/);
  assert.match(judgeActorIndex({ ...good, x4: "x4 0 0 0 0" }).join(), /outside the hub .* the player's is 0/);
  assert.match(judgeActorIndex({ ...good, x2hub: "" }).join(), /script x2 logged nothing at x2hub/);
});

test("the scripts use the p-code, the three functions and FQ_INDEX, and the pk3 holds a hub", () => {
  const words = Object.values(SCRIPTS).flat();
  for (const fn of [FN.SetActorIndex, FN.ActorIndex, FN.ActorByIndex]) assert.ok(words.includes(fn), `calls ${fn}`);
  assert.ok(words.includes(PCD.FUA_ACTORINDEX) && PCD.FUA_ACTORINDEX === 387);
  assert.ok(words.includes(FQ_INDEX) && FQ_INDEX === 18);
  assert.match(MAPINFO, /cluster 1\n\{\n\thub/);
  const files = buildActorIndexPk3().toString("latin1");
  for (const name of ["maps/MAP01.wad", "maps/MAP02.wad", "maps/MAP03.wad", "mapinfo.txt"]) assert.ok(files.includes(name), name);
});
