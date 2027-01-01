import test from "node:test";
import assert from "node:assert/strict";
import { buildMap, judgeLinks, judgeLaunch, WALKERS } from "../scenarios/leveleditchase.mjs";

const RIGHT = "rereads: 0 floors moved, 0 readings differ from a whole one, 0 numberings of areas; 0.000 ms each";

test("the map has the walkers behind the bar and the player before it", () => {
  const m = buildMap();
  assert.equal(m.things.filter((t) => t.type === 20020 && t.x > 1740).length, WALKERS);
  assert.ok(m.things.some((t) => t.type === 1 && t.x < 1724));
});

test("links are judged by the tool's own comparison, and no answer is a fault", () => {
  assert.deepEqual(judgeLinks("now", RIGHT), []);
  assert.match(judgeLinks("now", RIGHT.replace("moved, 0", "moved, 2"))[0], /2 readings/);
  assert.match(judgeLinks("now", "no maps")[0], /no maps to check/);
});

test("a launch passes only when every step and count is right", async () => {
  const said = { "puke 950": "GEO bar 128\nGEO done 1", "puke 951": "GEO added 1\nGEO done 1", "puke 952": "GEO removed 1\nGEO shown 1\nGEO done 1", "puke 953": "GEO there 8\nGEO done 1", "puke 954": "GEO split 1\nGEO done 1", "puke 955": "GEO joined 1\nGEO done 1" };
  const run = (other = {}, gates = [2, 1]) => {
    const left = [...gates];
    return judgeLaunch({}, {}, "vk", [], { exec: async (_c, line) => (line === "fua_dev_smartchase_do lines" ? `lines players and monsters teleport by: ${left.shift()}; by size` : ({ ...said, ...other })[line] ?? RIGHT), waitTics: async () => {} });
  };
  assert.equal((await run()).failed, 0);
  assert.match((await run({ "puke 953": "GEO there 3\nGEO done 1" })).line, /only 3 of 8/);
  assert.match((await run({}, [2, 2])).line, /one again: 2 lines teleport, not 1/);
  assert.match((await run({ "puke 951": "GEO added 0\nGEO done 1" })).line, /951 added/);
});
