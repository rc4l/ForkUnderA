// [Kaori-Chani] Hundreds of actors removed at once: the map, the bytes read and the faults.
import test from "node:test";
import assert from "node:assert/strict";
import { COUNT, DECORATE, GROUPS, LOUD, MARK, QUIET, buildCullPk3, bytesText, machineFaults,
  reportFaults, snapshotBytes } from "../scenarios/netlastcull.mjs";

test("only one kind's last frame makes an effect, and the map builds", () => {
  assert.equal(DECORATE.match(/A_SpawnItemEx/g).length, 1);
  assert.ok(DECORATE.indexOf("A_SpawnItemEx") < DECORATE.indexOf(`Actor ${QUIET}`));
  assert.ok(buildCullPk3().length > 0);
  assert.equal(new Set(GROUPS.flatMap((g) => [g.type, g.tid + 1000])).size, 4);
});

test("a client's snapshot bytes are summed by tic, other commands left out", () => {
  const names = { SVC: { 5: "SVC_EXTENDED" }, SVC2: { 7: "SVC2_SNAPSHOT", 8: "SVC2_OTHER" } };
  const line = (tic, client, ext, size) => ({ tic, client, id: 5, ext, size });
  const sent = snapshotBytes([line(1, 1, 7, 10), line(1, 1, 7, 5), line(2, 1, 7, 9),
    line(2, 1, 8, 99), line(1, 0, 7, 3)], names);
  assert.deepEqual(sent, [{ client: 0, sum: 3, most: 3 }, { client: 1, sum: 24, most: 15 }]);
  assert.match(bytesText(sent), /client 1 24 bytes, 15 in its fullest tic$/);
});

test("an actor left, an effect made and a record missing or untold are faults", () => {
  assert.deepEqual(machineFaults([{ c: "Other" }]), []);
  assert.match(machineFaults([{ c: LOUD }])[0], /1 ZxCullLoud are left/);
  assert.match(machineFaults([{ c: MARK }, { c: MARK }])[0], /2 effects of removed/);
  assert.deepEqual(reportFaults({ ends: COUNT, untold: 0 }), []);
  assert.equal(reportFaults({ ends: null, untold: null }).length, 1);
  assert.equal(reportFaults({ ends: COUNT, untold: 1 }).length, 1);
});
