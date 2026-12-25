import test from "node:test";
import assert from "node:assert/strict";
import { PAUSES, judgeUnseen, down, early, late, stopped, AWAY, TURNED_DIFF } from "../scenarios/unseenlifts.mjs";
import { SHAFTS, TRAVEL, VANTAGE } from "../scenarios/shaftlifts.mjs";

const good = () => PAUSES.map((p) => ({ name: p.name, held: true, state: { floor: 200, ceiling: 384 }, diff: 0.1, settledDiff: 0, turned: TURNED_DIFF + 40 }));

test("the floor passes each stage in turn on its way up", () => {
  const at = (holds) => Array.from({ length: TRAVEL + 1 }, (_, i) => SHAFTS[0].floor + i).filter((floor) => holds({ floor }));
  const stages = [down, early, late, stopped].map(at);
  for (let i = 1; i < stages.length; i++) assert.ok(Math.max(...stages[i - 1]) < Math.min(...stages[i]));
  for (const holds of [down, early, late, stopped]) assert.ok(!holds(undefined));
  assert.equal(Math.abs(AWAY.angle - VANTAGE.angle), 180);
});

test("a frame unlike the re-baked one, never held or never turned to the shafts fails", () => {
  assert.equal(judgeUnseen("vk", good()).failed, 0);
  for (const [i, bad, why] of [[0, { diff: 9 }, /lifted frame paused first seen halfway/], [1, { settledDiff: 9 }, /settled frame paused first seen once stopped/], [2, { held: false }, /no frame paused turned to/],
    [1, { diff: null, turned: null }, /no capture/], [2, { turned: 1 }, /shows no shaft/]]) {
    const pauses = good();
    Object.assign(pauses[i], bad);
    const v = judgeUnseen("vk", pauses);
    assert.equal(v.failed, 1);
    assert.match(v.line, why);
  }
});
