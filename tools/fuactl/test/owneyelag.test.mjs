import { test } from "node:test";
import assert from "node:assert/strict";
import { buildOwnEyePk3, CARRIED, decorate, GLDEFS, LIGHT, measure, MOST_LATER_MS, RUNS, runFaults, told } from "../scenarios/owneyelag.mjs";
import { CONFIGS } from "../scenarios/netowneyelag.mjs";

const run = (ms, over = {}) => ({ lag: { ms, aimed: 40, moved: 30 }, frames: 900, actors: { ahead: { n: 900, mean: 0.5, worst: 3, shake: 0.1, ...over } } });

test("a motion as late as inline passes and a tic later fails", () => {
  assert.deepEqual(runFaults("x", run(210 + MOST_LATER_MS - 1), run(210)), []);
  assert.match(runFaults("x", run(238.6), run(210))[0], /28\.6 ms later/);
});

test("an actor off its place, shaking off it or never drawn fails, and so does a run that did not run", () => {
  assert.match(runFaults("x", run(210, { mean: 6 }), run(210))[0], /6\.00 units off its place/);
  assert.deepEqual(runFaults("x", run(210, { mean: 6, worst: 11 }), run(210), { mirrored: true }), []);
  assert.match(runFaults("x", run(210, { worst: 11 }), run(210))[0], /at worst/);
  assert.match(runFaults("x", run(210, { n: 0 }), run(210))[0], /never drawn/);
  assert.match(runFaults("x", { ...run(210), lag: { ms: 210, aimed: 0, moved: 0 } }, run(210))[0], /measured nothing/);
});

test("every followed actor is in the map's DECORATE and measured, and the map builds", () => {
  for (const name of CARRIED) assert.match(decorate(true), new RegExp(`Actor ${name} `));
  assert.equal(decorate(false).split("CLIENTSIDEONLY").length - 1, 0);
  assert.equal(decorate(true).split("CLIENTSIDEONLY").length - 1, CARRIED.length - 1);
  assert.ok(buildOwnEyePk3().length > 1000);
  const rows = Array.from({ length: 300 }, (_, i) => ({ us: i * 5000, deg: 0.1, x: i, y: 0, yaw: 0, ...Object.fromEntries(CARRIED.flatMap((_, n) => [[`a${n}x`, i + 48], [`a${n}y`, 0]])) }));
  const lit = measure(rows.map((r) => ({ ...r, a5x: r.x + 40, a5y: 0, a6x: r.x, a6y: 0 }))).actors;
  assert.equal(lit.light.mean.toFixed(2), "8.00");
  assert.equal(lit.body.worst, 0);
  assert.match(GLDEFS, new RegExp(`object ${LIGHT.replace(".light", "")}\\b`));
  const m = measure(rows);
  assert.deepEqual(Object.keys(m.actors).sort(), ["ahead", "beside", "orbit", "slow", "stuck"]);
  assert.match(told(m), /ms, 300 frames; ahead 0\.00\/0\.00/);
});

test("the first run is inline and the rest are not, and a client runs them at level 3", () => {
  assert.deepEqual(RUNS.map((r) => r.cvars.fua_gamethread), RUNS.map((r) => (r.against ? 1 : 0)));
  for (const r of RUNS) if (r.against) assert.ok(RUNS.slice(0, RUNS.indexOf(r)).some((b) => b.name === r.against && b.cvars.vid_maxfps === r.cvars.vid_maxfps));
  for (const c of CONFIGS) assert.equal(c.serverCvars.fua_snap_nolegacy, 3);
});
