// [Doruk-Aksoy] Tests for netsync's pure judges.
import test from "node:test";
import assert from "node:assert/strict";
import { judgeTotals } from "../scenarios/netsync.mjs";

test("judgeTotals names each client whose monster total is not the server's", () => {
  assert.deepEqual(judgeTotals(1, [{ who: "player 7841", total: 1 }]), []);
  assert.deepEqual(judgeTotals(1, [{ who: "player 7841", total: 2 }, { who: "observer 7842", total: 1 }]), ["player 7841 counts 2 monsters, the server 1"]);
});
