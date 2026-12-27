// [Kaori-Chani] netmissilecarry's own rules, with no engine: every missile flies through every cut,
// each cut loses two of its places, and what a client's report is faulted for.
import { test } from "node:test";
import assert from "node:assert/strict";
import { AFTER, APART, buildCarryPk3, carriedIn, carryFaults, CUT, cutFaults, CUT_EVERY, CUT_FROM,
  CUTS, HALL, SHOTS, SPEED, SPOT_X } from "../scenarios/netmissilecarry.mjs";

test("every missile is in the air from the first cut to the last report", () => {
  assert.ok(buildCarryPk3().length > 0);
  assert.ok(CUT_FROM > SHOTS * APART);
  const last = CUT_FROM + ((CUTS - 1) * CUT_EVERY) + CUT + AFTER;
  assert.ok(Math.floor((HALL - SPOT_X) / SPEED) > last);
  assert.equal(CUT, 2 * 15, "two of the server's waits");
  assert.ok(CUT_EVERY - CUT > 2 * 15, "places heard again between two cuts");
});

test("a client's reports are added up", () => {
  const line = (e, f) => `[snap] missiles: 0 stepped (no bit), ${e} extrap, ${f} FROZEN at cap `
    + "1000ms | age worst 9\n";
  assert.deepEqual(carriedIn(line(50, 0) + "x\n" + line(60, 7)),
    { extrap: 110, frozen: 7, ms: 1000 });
  assert.deepEqual(carriedIn(""), { extrap: 0, frozen: 0, ms: null });
});

test("a held missile, none carried, and a link not cut are faults", () => {
  assert.deepEqual(carryFaults({ extrap: 90, frozen: 0, ms: 1429 }), []);
  assert.equal(carryFaults({ extrap: 90, frozen: 1, ms: 1000 }).length, 1);
  assert.equal(carryFaults({ extrap: 0, frozen: 0, ms: null }).length, 1);
  assert.deepEqual(cutFaults(CUTS * CUT * 2, 2), []);
  assert.equal(cutFaults(9, 2).length, 1);
  assert.equal(cutFaults(null, 2).length, 1);
});
