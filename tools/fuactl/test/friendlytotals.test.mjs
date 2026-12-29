import { test } from "node:test";
import assert from "node:assert/strict";
import { buildFriendlyTotalsPk3, totalFaults, guardFaults, rowMap, ROWS, TOTAL, GUARDS, CONFIGS, DECORATE, RESPAWN_TICS, RESPAWNED_TICS } from "../scenarios/friendlytotals.mjs";

test("only the hostile monster counts, and every row stands in MAP01 and in a map of its own", () => {
  assert.equal(TOTAL, 1);
  assert.equal(GUARDS, 3);
  const text = buildFriendlyTotalsPk3().toString("latin1");
  for (const map of ["MAP01", ...ROWS.map((_, i) => rowMap(i))]) assert.ok(text.includes(`maps/${map}.wad`), map);
  for (const type of new Set(ROWS.map((r) => r.type))) assert.ok(DECORATE.includes(` ${type}\n`), `${type} is defined`);
  assert.ok(RESPAWNED_TICS >= RESPAWN_TICS + 32);
  assert.deepEqual(CONFIGS.map((c) => c.serverCvars.fua_snap_nolegacy), [3]);
});

test("a machine is named when its total is not the map's", () => {
  assert.deepEqual(totalFaults("t", [{ role: "server", total: 1 }, { role: "latejoin", total: 1 }]), []);
  assert.deepEqual(totalFaults("t", [{ role: "server", total: -2 }, { role: "latejoin", total: 1 }]), ["t: the server counts -2, not 1"]);
});

test("the living guards are counted apart from the dead and from other monsters", () => {
  const rows = [{ c: "ZxTotalGuard", health: 20 }, { c: "ZxTotalGuard", health: -5 }, { c: "ZxTotalHostile", health: 20 }];
  assert.deepEqual(guardFaults("t", rows, 1), []);
  assert.deepEqual(guardFaults("t", rows, 0), ["t: 1 guards alive, not 0"]);
});
