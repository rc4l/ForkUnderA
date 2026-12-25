import { test } from "node:test";
import assert from "node:assert/strict";
import { judgeFastStrafe, wholeSum, buildFastStrafePk3, SCRIPTS, DECORATE, STRAFE_SUM } from "../scenarios/faststrafe.mjs";
import { ACSF } from "../src/acs.mjs";

const log = (sum, hits, now) => `s1 ${sum} ${hits} ${now}`;
const good = { free: log(wholeSum(5, 2), 5, 2), held: log(wholeSum(9, 3), 9, 3), loaded: log(wholeSum(9, 3), 9, 3), released: log(wholeSum(14, 0), 14, 0) };

test("a strafe's reads sum to 3 + 2 + 1, less the ones still to come", () => {
  assert.equal(STRAFE_SUM, 6);
  assert.deepEqual([0, 1, 2, 3].map((now) => wholeSum(2, now)), [12, 12, 11, 9]);
});

test("the run passes with whole strafes and names each wrong step", () => {
  assert.deepEqual(judgeFastStrafe(good), []);
  assert.match(judgeFastStrafe({ ...good, free: log(0, 0, 0) }).join(), /while it chased the monster strafed 0 times/);
  assert.match(judgeFastStrafe({ ...good, free: log(28, 5, 2) }).join(), /while it chased its counts summed 28 over 5 strafes at count 2, not 29/);
  assert.match(judgeFastStrafe({ ...good, held: log(wholeSum(9, 1), 9, 1) }).join(), /once held the held monster's count is 1, not 3/);
  // [Doruk-Aksoy] A load that lost the count reads 0 where the held monster read 3.
  assert.match(judgeFastStrafe({ ...good, loaded: log(wholeSum(9, 3), 9, 0) }).join(), /after the load its counts summed 51 .* the held monster's count is 0/);
  assert.match(judgeFastStrafe({ ...good, loaded: log(wholeSum(8, 3), 8, 3) }).join(), /the load read 45 over 8 strafes, not the saved 51 over 9/);
  assert.match(judgeFastStrafe({ ...good, released: log(wholeSum(9, 0), 9, 0) }).join(), /after the release the monster strafed 9 times, not at least 10/);
  assert.match(judgeFastStrafe({ ...good, released: "" }).join(), /script s1 logged nothing/);
});

test("the monster reads its count through DECORATE and the scripts read and set its user variables", () => {
  assert.match(DECORATE, /A_FastChase/);
  assert.match(DECORATE, /FastChaseStrafeCount == 3/);
  assert.ok(SCRIPTS[1].includes(ACSF.GetUserVariable) && ACSF.GetUserVariable === 25);
  assert.ok(SCRIPTS[2].includes(ACSF.SetUserVariable) && ACSF.SetUserVariable === 24);
  assert.ok(buildFastStrafePk3().toString("latin1").includes("decorate.txt"));
});
