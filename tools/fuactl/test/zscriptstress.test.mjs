// [rc4l] trial_stress's timing: its room, UZDoom's profilethinkers reports, and its gate rows.
import { test } from "node:test";
import assert from "node:assert/strict";
import { buildStressMap, buildStressPk3, profileTotals, stressRow, uzdoomStressRun, RUNNERS } from "../scenarios/zscriptstress.mjs";

test("the room holds the player alone, and the pk3 carries it as MAP01 beside the trial's files", () => {
  const text = buildStressMap().toString("latin1");
  assert.equal((text.match(/type = 1;/g) || []).length, 1);
  const pk3 = buildStressPk3().toString("latin1");
  for (const name of ["maps/MAP01.wad", "zscript.zs", "decorate.txt", "mapinfo.txt"]) assert.ok(pk3.includes(name), name);
});

test("each report is its classes' summed total, colour codes aside", () => {
  const log = [
    "Total, ms   Averg, ms   Calls   Actor class",
    "----------  ----------  ------  --------------------",
    "\x1cK  1.500000  \x1cK  0.000750  \x1cK  2000  StressMover",
    "  0.250000    0.250000       1  DoomPlayer",
    "noise 3.0",
    "Total, ms   Averg, ms   Calls   Actor class",
    "  2.000000    0.001000    2000  StressMover",
  ].join("\n");
  assert.deepEqual(profileTotals(log), [1.75, 2]);
  assert.deepEqual(profileTotals("nothing here"), []);
});

test("a reading is a gate row, unavailable when it is not a number", () => {
  assert.deepEqual(stressRow("script", 1.5), { name: "zsstress/script", unit: "ms", available: true, p50: 1.5, p99: 1.5 });
  assert.equal(stressRow("decorate", NaN).available, false);
});

test("a UZDoom run reads the median report, and says why it has none", () => {
  const seen = [];
  const report = (ms) => `Total, ms   Averg, ms   Calls   Actor class\n  ${ms.toFixed(6)}    0.001000    2000  StressMover`;
  const ok = uzdoomStressRun(RUNNERS[0], 1, { run: (o) => { seen.push(o); return ["MAP01 - Trial", report(3), report(1), report(2)].join("\n"); } });
  assert.equal(ok.reading, 2);
  assert.deepEqual(ok.faults, []);
  assert.match(seen[0].chain, /^wait 2;summon StressRunner;wait \d+;profilethinkers 8;/);
  assert.deepEqual(seen[0].extra, ["+vm_jit", 1]);
  const none = uzdoomStressRun(RUNNERS[1], 0, { run: () => "" });
  assert.ok(Number.isNaN(none.reading));
  assert.deepEqual(none.faults, ["UZDoom never entered MAP01", "no profilethinkers report"]);
});
