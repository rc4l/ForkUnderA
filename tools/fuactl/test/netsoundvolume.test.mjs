import { test } from "node:test";
import assert from "node:assert/strict";
import { STEPS, heardVolume, humVolumes, judgeReads, buildPk3, DECORATE, CONFIGS } from "../scenarios/netsoundvolume.mjs";

test("a volume is read back as the wire's byte leaves it", () => {
  assert.equal(heardVolume(0.25), "0.24");
  assert.equal(heardVolume(0.5), "0.50");
  assert.equal(heardVolume(1), "1.00");
});

test("listsoundchannels' hum lines give one volume each", () => {
  const text = "fua/hum at (192.0, 0.0, 128.0), channel 4, flags 0x101, volume 0.24, gain 0.0000\nfua/other at (0,0,0), channel 4, flags 0x1, volume 1.00\n";
  assert.deepEqual(humVolumes(text), ["0.24"]);
  assert.deepEqual(humVolumes(""), []);
});

test("each machine is judged on one copy at each step's volume", () => {
  const ok = STEPS.map((step) => ({ who: "the player", step, got: [heardVolume(step.volume)] }));
  assert.equal(judgeReads("x", ok).failed, 0);
  assert.match(judgeReads("x", [{ who: "the player", step: STEPS[0], got: ["1.00"] }]).line, /hears the hum at 1.00, not 0.24/);
  assert.match(judgeReads("x", [{ who: "the late joiner", step: STEPS[1], got: [] }]).line, /plays 0 copies of the hum, not 1/);
});

test("the pk3 holds the emitter and both netgames run, the snapshot one too", () => {
  assert.ok(buildPk3().length > 500);
  assert.match(DECORATE, /Actor ZxHum \d+/);
  assert.deepEqual(CONFIGS.map((c) => c.name), ["lan", "snap", "snap3"]);
  assert.ok(CONFIGS[1].serverCvars.fua_snap);
});

test("snap3 runs the server at level 3", () => {
  const snap3 = CONFIGS.find((c) => c.name === "snap3");
  assert.equal(snap3.serverCvars.fua_snap, 1);
  assert.equal(snap3.serverCvars.fua_snap_nolegacy, 3);
});
