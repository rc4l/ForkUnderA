// [Kaori-Chani] Climbing actors: the climb a wrong place shows by, and the frames between effects.
import test from "node:test";
import assert from "node:assert/strict";
import { CEILING, WHEN, WHERE } from "../scenarios/netlastframes.mjs";
import { CASES, CLIMBS, CONFIGS, STEP, buildClimbFramesPk3, framesText }
  from "../scenarios/netclimbframes.mjs";

test("a tic's climb is more than a marker may be off, below the ceiling and by its spot", () => {
  const tics = 1 + 5 * STEP;
  assert.ok(CLIMBS > WHEN);
  assert.ok(64 + CLIMBS * tics < CEILING);
  assert.ok(Math.max(...CASES.map((c) => c.x)) / 16 * tics < WHERE);
});

test("a missile and two others go straight up, one marked at once, and one missile aslant", () => {
  assert.deepEqual(CASES.map((c) => [/MISSILE/.test(c.props), c.x, Boolean(c.atOnce)]),
    [[true, 0, false], [false, 0, false], [false, 0, true], [true, 1, false]]);
  for (const c of CASES) {
    const text = framesText(c);
    assert.ok(text.startsWith(`    BAL1 B 1 A_ChangeVelocity(${c.x / 16}, 0, ${CLIMBS})\n`));
    assert.equal(text.includes(`${CLIMBS})\n    TNT1 A 0`), Boolean(c.atOnce), c.name);
    assert.equal(text.match(new RegExp(`BAL1 D ${STEP}\\n`, "g")).length, 3, c.name);
  }
  assert.ok(buildClimbFramesPk3().toString("latin1").includes("decorate.txt"));
  assert.deepEqual(CONFIGS.map((c) => c.name), ["snap3", "snap3threaded"]);
});
