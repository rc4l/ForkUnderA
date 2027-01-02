// [Kaori-Chani] A monster for each tic of the loop, freezes longer than a wrong guess was kept, and
// a judge that tells an act made twice and a loop with none, and leaves out the watch's own first.
import test from "node:test";
import assert from "node:assert/strict";
import { CONFIGS, DECORATE, FREEZE_TICS, PERIOD, SLACK, actFaults, actsOf, buildFreezeActsPk3 }
  from "../scenarios/netfreezeacts.mjs";

const all = (times) => [...Array(PERIOD).keys()].map((k) => times(k)
  .map((t) => `zxact ${k} ${t}\n`).join("")).join("");
const loops = (k) => [10, 10, 11 + k, 11 + k + PERIOD, 11 + k + 2 * PERIOD];

test("each tic of the loop is a monster's, and a freeze's solid part is over 64 tics", () => {
  assert.equal(DECORATE.match(/Actor ZxAct\d+ /g).length, PERIOD);
  assert.ok(FREEZE_TICS - 128 > 64);
  assert.ok(PERIOD - SLACK > 8);
  assert.deepEqual(CONFIGS.map((c) => c.name), ["legacy", "snap3", "snap3threaded"]);
  assert.ok(buildFreezeActsPk3().length > 1000);
});

test("an act a loop passes, whatever the watch's first tic found", () => {
  assert.deepEqual(actFaults(actsOf(all(loops))), []);
});

test("an act made twice, a loop without one and a monster that never acted are told", () => {
  const twice = all((k) => (k === 7 ? [10, 20, 65, 69, 110] : loops(k)));
  assert.match(actFaults(actsOf(twice))[0], /^1 acts came again too soon/);
  assert.match(actFaults(actsOf(twice))[0], /monster 7 after 4 tics/);
  const missed = all((k) => (k === 3 ? [10, 20, 65, 155] : loops(k)));
  assert.match(actFaults(actsOf(missed))[0], /1 loops went without an act, such as monster 3/);
  assert.match(actFaults(actsOf(all((k) => (k ? loops(k) : [10]))))[0], /monster 0 acted 0 times/);
});
