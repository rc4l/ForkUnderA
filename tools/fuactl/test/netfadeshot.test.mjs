// [MGOOOOOO] netfadeshot's judge of how many effects a client made and where.
import test from "node:test";
import assert from "node:assert/strict";
import { APART, CONFIGS, DECORATE, KINDS, LIFE, SLACK, buildFadePk3, fadeFaults } from "../scenarios/netfadeshot.mjs";

const [{ mark: MARK, said: SAID }] = KINDS;
const at = (c, xs) => xs.map((x) => ({ c, x, y: 128 })), said = at(SAID, [500, 520]);

test("an effect made twice, not at all or far off is a fault", () => {
  assert.deepEqual(fadeFaults(at(MARK, [500, 520 + SLACK]), said), []);
  assert.deepEqual(fadeFaults(at(MARK, [500, 500, 520]), said), ["it made 3 effects where the server's fading missiles made 2"]);
  assert.deepEqual(fadeFaults(at(MARK, [500, 521 + SLACK]), said), [`1 of its fading effects stand over ${SLACK} units off the server's`]);
  assert.deepEqual(fadeFaults([], said), ["it made 0 effects where the server's fading missiles made 2"]);
  assert.deepEqual(fadeFaults(at(KINDS[1].mark, [500, 520]), said), ["it made 0 effects where the server's fading missiles made 2", "it made 2 effects where the server's near missiles made 0", `2 of its near effects stand over ${SLACK} units off the server's`], "each kind by its own");
});

test("a missile is gone before the next, and one lane has a ping", () => {
  assert.ok(LIFE < APART);
  for (const { shot, ways = [0], twin } of KINDS) {
    assert.equal(DECORATE.split(`A_FireCustomMissile("${shot}"`).length - 1, ways.length, shot);
    assert.equal(DECORATE.includes(`A_FireCustomMissile("${shot}Twin"`), Boolean(twin), shot);
  }
  assert.equal(DECORATE.split("+RANDOMIZE").length - 1, 3, "one with a Death, one with none and one that goes round");
  assert.ok(DECORATE.includes("NoDelay") && buildFadePk3().toString("latin1").includes("decorate.txt"));
  assert.deepEqual(CONFIGS.map((c) => [c.name, c.lag]), [["snap3", undefined], ["snap3ping100", "100"], ["snap3ping300", "300"]]);
});
