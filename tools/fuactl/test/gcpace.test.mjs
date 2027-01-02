import { test } from "node:test";
import assert from "node:assert/strict";
import { buildGcPaceWad, workOf, judgeWork, DECORATE, COUNTER, LIMITS, LITTER_TICS } from "../scenarios/gcpace.mjs";
import { readWad } from "../src/udmf.mjs";

test("the map carries the actors that litter it", () => {
  assert.ok(readWad(buildGcPaceWad()).some((l) => l.name === "DECORATE"));
  assert.equal(DECORATE.match(/A_SpawnItemEx/g).length, LITTER_TICS);
});

test("a capture's work is read from its counter, frames without any left out", () => {
  assert.deepEqual(workOf(`frame,${COUNTER}\n1,0\n2,500\n3,\n4,300\n`), [500, 300]);
  assert.equal(workOf("frame,frame/ms\n1,4\n"), null);
});

test("only a collection spread over enough frames, none doing much of it, passes", () => {
  const even = Array(LIMITS.frames).fill(100);
  assert.deepEqual(judgeWork(even), []);
  assert.match(judgeWork(null)[0], /no counter/);
  assert.match(judgeWork([100, 90])[0], /took 2 frames/);
  assert.match(judgeWork([...even, LIMITS.frames * 100])[0], /did 50%/);
});
