import { test } from "node:test";
import assert from "node:assert/strict";
import { buildNetMap, CONFIGS, judgeDone, judgeLean } from "../scenarios/netsensechase.mjs";
import { walkVerdict, FEWEST_ROUNDS } from "../scenarios/netsmartchase.mjs";
import { laneY } from "../scenarios/sensechase.mjs";
import { parseUdmf } from "../src/udmf.mjs";

const row = (soar, dive, aside = 0) => ({ SnSoar: { x: soar[0], z: soar[1] }, SnDive: { x: dive[0], z: dive[1] }, SnHalf: { y: laneY(1) + aside }, SnShot: {} });
const GOOD = [row([600, 40], [1700, 180]), row([1100, 270], [2400, 60], -40), row([2000, 60], [2100, 200])];

test("the server's monsters must have done what the clients follow", () => {
  assert.match(judgeDone("a", GOOD).line, /^PASS a/);
  assert.match(judgeDone("a", [GOOD[0], GOOD[2]]).line, /never flew over the ledge; SnDive did not .*; SnHalf stepped aside by 0 units only/);
  assert.match(judgeDone("a", GOOD.slice(0, 2)).line, /FAIL a: SnDive did not cruise, dive and climb back$/);
  assert.match(judgeDone("a", GOOD.map(({ SnShot, ...r }) => r)).line, /^FAIL a: no shot was fired$/);
  assert.equal(judgeDone("a", []).failed, 1);
});

test("a client must draw the banking flyer leaning into its turns", () => {
  const turning = (roll) => Array.from({ length: FEWEST_ROUNDS }, (_, i) => ({ facing: (350 + i * 4) % 360, roll }));
  assert.match(judgeLean("a", turning(340)).line, /^PASS a: drew SnSoar leaning up to 20\.0 degrees, into its turns/);
  assert.match(judgeLean("a", turning(20)).line, /^FAIL a: .* not into its turns/);
  for (const rows of [turning(0), turning(355), turning(320), turning(340).slice(1), []]) assert.equal(judgeLean("a", rows).failed, 1);
});

test("each client has a start of its own", () => {
  const starts = parseUdmf(buildNetMap().textmap()).thing.filter((t) => t.type <= 4);
  assert.deepEqual(starts.map((t) => t.type), [1, 2]);
  assert.notEqual(starts[0].y, starts[1].y);
});

test("a flyer at another height on a client fails, and only level 3 is played", () => {
  const rounds = Array(FEWEST_ROUNDS).fill([]), far = [{ what: "SnDive 7 20.00 units apart", apart: 20 }];
  assert.match(walkVerdict("a", rounds, 8, "Sn").line, /^PASS/);
  assert.match(walkVerdict("a", [...rounds, far], 8, "Sn").line, /^FAIL a: worst offset 20\.0/);
  assert.match(walkVerdict("a", [...rounds, far]).line, /^PASS/);
  assert.ok(CONFIGS.length === 2 && CONFIGS.every((c) => c.serverCvars.fua_snap_nolegacy === 3 && c.observers === 1));
});
