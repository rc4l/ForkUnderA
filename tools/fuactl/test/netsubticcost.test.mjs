import test from "node:test";
import assert from "node:assert/strict";
import { IMPS, FIRST_TID, SPEED, MAX_SHARE, MAX_GROWTH, MIN_MOVED, SPEED_LOG, SCRIPTS, tids, buildCostPk3, serverSent, subTicWire,
  speedRead, impsMoved, costFaults, costText, shareOf, growthOf } from "../scenarios/netsubticcost.mjs";

const line = (r, rb, s, sb) => `[snap] sub-tic wire: ${r} records told a phase and carry (${rb} B) | ${s} sets told timing values (${sb} B)`;
const win = (kB, bytes = 0, records = 0, sets = 0) => ({ server: { reports: 15, kB }, client: { reports: 15, records, recordBytes: 2 * records, sets, setBytes: 0, bytes } });
const good = () => ({ plain: win(18), sped: win(18.5, 200, 100), told: { sets: IMPS }, speed: SPEED * 65536, moved: IMPS });

test("the imps and scripts are the shape the judge reads", () => {
  assert.equal(tids().length, IMPS);
  assert.equal(tids()[0], FIRST_TID);
  assert.deepEqual(SCRIPTS.map((s) => s.number), [1, 2]);
  assert.ok(buildCostPk3().length > 0);
});

test("the server's sends and the client's sub-tic lines are summed from a log", () => {
  assert.deepEqual(serverSent("[snap] sent 40 packets, 1.5 kB (1.5 kB/s)\nx\n[snap] sent 39 packets, 2.0 kB (2.0 kB/s)"), { reports: 2, kB: 3.5 });
  assert.deepEqual(serverSent(""), { reports: 0, kB: 0 });
  assert.deepEqual(subTicWire(`${line(3, 6, 1, 9)}\n${line(2, 4, 0, 0)}`), { reports: 2, records: 5, recordBytes: 10, sets: 1, setBytes: 9, bytes: 19 });
  assert.deepEqual(subTicWire(null), { reports: 0, records: 0, recordBytes: 0, sets: 0, setBytes: 0, bytes: 0 });
});

test("the speed the server read back is its last log line's", () => {
  assert.equal(speedRead(`${SPEED_LOG} 65536\n${SPEED_LOG} 131072`), 131072);
  assert.equal(speedRead("nothing"), null);
});

test("an imp moved when it walked past the threshold, matched by net id", () => {
  const before = [{ c: "DoomImp", id: 1, x: 0, y: 0 }, { c: "DoomImp", id: 2, x: 0, y: 0 }, { c: "DoomPlayer", id: 3, x: 0, y: 0 }];
  const after = [{ c: "DoomImp", id: 1, x: 20, y: 0 }, { c: "DoomImp", id: 2, x: 4, y: 0 }, { c: "DoomPlayer", id: 3, x: 99, y: 0 }, { c: "DoomImp", id: 9, x: 99, y: 0 }];
  assert.equal(impsMoved(before, after), 1);
  assert.equal(impsMoved(null, null), 0);
});

test("a clean run has no faults and its line names both windows", () => {
  const r = good();
  assert.deepEqual(costFaults(r), []);
  assert.match(costText(r.plain, r.sped), /plain.*sped \(1\.03x\).*100 records/);
  assert.equal(shareOf({ server: { kB: 0 }, client: { bytes: 5 } }), 0);
  assert.equal(growthOf({ server: { kB: 0 } }, { server: { kB: 5 } }), 0);
});

test("each fault is named", () => {
  const cases = [
    [(r) => { r.speed = null; }, /read its imps' Missile speed back as null/],
    [(r) => { r.moved = MIN_MOVED - 1; }, /imps moved while hunting/],
    [(r) => { r.plain.client.reports = 0; }, /no sub-tic wire line in the plain window/],
    [(r) => { r.sped.server.kB = 0; }, /no snapshot bytes in the sped window/],
    [(r) => { r.plain.client.bytes = 2; r.plain.client.records = 1; }, /with no speed set the wire still carried 1 phases/],
    [(r) => { r.plain.client.sets = 1; }, /still carried 0 phases and carries and 1 timing sets/],
    [(r) => { r.told.sets = IMPS - 1; }, /told timing values in 19 sets/],
    [(r) => { r.sped.client.records = 0; }, /no record told a sped imp's phase and carry/],
    [(r) => { r.sped.client.bytes = Math.ceil(MAX_SHARE * 18.5 * 1024) + 50; }, /sub-tic fields took .*% of the snapshot bytes/],
    [(r) => { r.sped.server.kB = 18 * MAX_GROWTH + 1; }, /stream grew .*x with the speeds set/],
  ];
  for (const [spoil, want] of cases) {
    const r = good();
    spoil(r);
    assert.ok(costFaults(r).some((f) => want.test(f)), `${want} in ${costFaults(r).join("; ")}`);
  }
});
