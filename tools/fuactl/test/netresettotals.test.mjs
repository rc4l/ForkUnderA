import { test } from "node:test";
import assert from "node:assert/strict";
import { buildResetTotalsWad, totalFaults, MONSTERS, KILLED, CONFIGS } from "../scenarios/netresettotals.mjs";

test("the map holds its monsters as deaf imps and zombiemen apart from the players' starts", () => {
  const text = buildResetTotalsWad().toString("latin1");
  assert.equal((text.match(/type = 3004;/g) || []).length + (text.match(/type = 3001;/g) || []).length, MONSTERS);
  assert.equal((text.match(/ambush = true;/g) || []).length, MONSTERS);
  assert.equal((text.match(/type = 3001;/g) || []).length, KILLED);
  assert.deepEqual(CONFIGS.map((c) => c.serverCvars.fua_snap_nolegacy), [2, 3]);
});

test("a machine is named when its total is not the server's, and the server when it is not the map's", () => {
  const ok = [{ role: "server", total: MONSTERS }, { role: "player", total: MONSTERS }];
  assert.deepEqual(totalFaults("t", ok), []);
  assert.deepEqual(totalFaults("t", [{ role: "server", total: MONSTERS }, { role: "latejoin", total: MONSTERS * 2 }]),
    [`t: the late joiner counts ${MONSTERS * 2} monsters, the server ${MONSTERS}`]);
  assert.deepEqual(totalFaults("t", [{ role: "server", total: 7 }, { role: "observer", total: 7 }]), [`t: the server counts 7 monsters, not the map's ${MONSTERS}`]);
});
