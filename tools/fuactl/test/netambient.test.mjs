// [Kaori-Chani] The ambient scenario: its dormant ambient sound and SNDINFO, the two scripts that
// switch it, its configs, and the judge of a client's channels with it on and then off.
import test from "node:test";
import assert from "node:assert/strict";
import { PCD } from "../src/acs.mjs";
import { SPECIAL, THING } from "../src/doomnums.mjs";
import { SOUND, SNDINFO, AMBIENT, AMBIENT_TID, AMBIENT_SPOT, SCRIPTS, CONFIGS, buildAmbientMap,
  buildAmbientPk3, playing, ambientFaults } from "../scenarios/netambient.mjs";

test("one dormant AmbientSound, tidded, playing ambient sound 1, a continuous point loop", () => {
  const ambients = buildAmbientMap().things.filter((t) => t.type === THING.AmbientSound);
  assert.equal(ambients.length, 1);
  const [a] = ambients;
  assert.deepEqual([a.x, a.y, a.id, a.arg0, a.dormant],
    [...AMBIENT_SPOT, AMBIENT_TID, AMBIENT, true]);
  assert.equal(SNDINFO, `${SOUND} zxhum\n$ambient 1 ${SOUND} point continuous 1.0\n`);
  const text = buildAmbientPk3().toString("latin1");
  assert.ok(text.includes("sounds/zxhum.wav") && text.includes("sndinfo.txt"));
});

test("script 1 activates the ambient sound's tid and script 2 deactivates it", () => {
  const [on, off] = SCRIPTS.map((s) => s.code);
  for (const code of [on, off]) assert.ok(code.every(Number.isInteger));
  assert.deepEqual(on, [PCD.PUSHNUMBER, AMBIENT_TID, PCD.LSPEC1, SPECIAL.Thing_Activate,
    PCD.TERMINATE]);
  assert.deepEqual(off, [PCD.PUSHNUMBER, AMBIENT_TID, PCD.LSPEC1, SPECIAL.Thing_Deactivate,
    PCD.TERMINATE]);
});

test("the configs are legacy, then level 3", () => {
  assert.deepEqual(CONFIGS.map((c) => c.name), ["legacy", "snap3"]);
  assert.deepEqual(CONFIGS.map((c) => c.serverCvars.fua_snap_nolegacy), [0, 3]);
});

test("ambientFaults wants the loop playing once on and stopped once off", () => {
  const one = "zx/hum at (320.0, 256.0, 0.0), channel 1, flags 0x40\n1 sounds playing\n";
  assert.equal(playing(one), 1);
  assert.equal(playing("0 sounds playing\n"), 0);
  assert.deepEqual(ambientFaults(1, 0), []);
  assert.deepEqual(ambientFaults(1, 1), [`${SOUND} still plays on 1 channel(s) once switched off`]);
  assert.deepEqual(ambientFaults(0, 0), ["the ambient sound never played once switched on"]);
});
