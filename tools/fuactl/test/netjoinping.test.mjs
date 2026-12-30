// [Kaori-Chani] netjoinping's judge: a fake ping must slow every stage of a join, not one.
import { test } from "node:test";
import assert from "node:assert/strict";
import { joinFaults, joinMs, MIN_TRIPS, PING } from "../scenarios/netjoinping.mjs";

test("a join slowed by three round trips passes, and one slowed by a single trip fails", () => {
  assert.deepEqual(joinFaults(900, 900 + 3 * PING), []);
  assert.match(joinFaults(900, 900 + PING)[0],
    /added 1\.0 round trips .*900 ms without it, 2400 with/);
  assert.match(joinFaults(900, NaN)[0], /added NaN/);
  assert.ok((MIN_TRIPS > 1) && (PING < 3000));
});

test("a join is timed from its connect to the level, without its launch", async () => {
  let clock = 0;
  const step = (ms) => async () => { clock += ms; };
  const add = async (set, spec, deps) => {
    assert.deepEqual([spec.via, spec.lag], ["console", PING]);
    clock += 5000;
    await deps.exec({}, "connect 127.0.0.1:1");
    await deps.waitInLevel({});
    await deps.exec({}, "join");
  };
  const ms = await joinMs({}, PING, { add, exec: step(200), waitInLevel: step(700),
    now: () => clock });
  assert.equal(ms, 900);
});
