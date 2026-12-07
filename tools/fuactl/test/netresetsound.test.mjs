// [Kaori-Chani] The reset-sound scenario: its barrel, sound and scripts, its survival configs, and
// the judge of a client's channels before and after the reset.
import test from "node:test";
import assert from "node:assert/strict";
import { ACSF, PCD } from "../src/acs.mjs";
import { SOUND, SNDINFO, SPOT, HUMMER, THING_SPAWN, BARREL_SPAWN, MAP_SPOT, SCRIPTS, CONFIGS,
  buildResetSoundMap, buildResetSoundPk3, playing, soundFaults }
  from "../scenarios/netresetsound.mjs";

test("a spot, a barrel spawned on it, and a long sound played on the barrel a second later", () => {
  assert.ok(buildResetSoundMap().things.some((t) => t.type === MAP_SPOT && t.id === SPOT));
  const [spawn, sound] = SCRIPTS.map((s) => s.code);
  assert.deepEqual(spawn.slice(0, 10), [PCD.PUSHNUMBER, SPOT, PCD.PUSHNUMBER, BARREL_SPAWN,
    PCD.PUSHNUMBER, 0, PCD.PUSHNUMBER, HUMMER, PCD.LSPEC1 + 3, THING_SPAWN]);
  assert.ok(sound.includes(ACSF.PlaySound) && sound.includes(HUMMER));
  assert.equal(SNDINFO, "zx/hum zxhum\n");
  const text = buildResetSoundPk3().toString("latin1");
  assert.ok(text.includes("sounds/zxhum.wav") && text.includes("sndinfo.txt"));
});

test("the configs are survival at every level", () => {
  assert.deepEqual(CONFIGS.map((c) => c.name), ["legacy", "snap", "snap3"]);
  assert.deepEqual(CONFIGS.map((c) => c.serverCvars.fua_snap_nolegacy), [0, 2, 3]);
  for (const c of CONFIGS) assert.equal(c.serverCvars.survival, 1);
});

test("soundFaults wants the sound playing before the reset and stopped after it", () => {
  const two = "zx/hum at (1.0, 2.0, 3.0), channel 2\nzx/hum at (1.0, 2.0, 3.0), channel 4\n";
  assert.equal(playing(two), 2);
  assert.equal(playing("2 sounds playing\n"), 0);
  assert.deepEqual(soundFaults(1, 0), []);
  assert.deepEqual(soundFaults(1, 1), [`${SOUND} still plays on 1 channel(s) after the reset`]);
  assert.deepEqual(soundFaults(0, 0), ["the sound never played before the reset"]);
});
