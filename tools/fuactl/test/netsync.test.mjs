// [Doruk-Aksoy] Tests for netsync's pure judges.
import test from "node:test";
import assert from "node:assert/strict";
import { judgeTotals } from "../scenarios/netsync.mjs";

test("judgeTotals names each client whose monster total or dead count is not the server's", () => {
  const server = { total: 1, killed: 1 };
  assert.deepEqual(judgeTotals(server, [{ who: "player", total: 1, killed: 1 }]), []);
  assert.deepEqual(judgeTotals(server, [{ who: "player", total: 2, killed: 1 }, { who: "observer", total: 1, killed: 0 }]),
    ["player counts 2 monsters, the server 1", "observer counts 0 dead, the server 1"]);
});
