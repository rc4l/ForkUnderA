import { test } from "node:test";
import assert from "node:assert/strict";
import { playingSynth, judgeSong, judgeDefaults, judgeFallback, songMidi, buildMidiDefaultPk3, SONG, DEVICES } from "../scenarios/mididefault.mjs";

const FLUID = "FluidSynth: Voices: \x1cK  3\x1c-/\x1cI 64\x1c-(\x1cG128\x1c-)\x1cK  0.20\x1c-% CPU   Reverb: \x1cK  1 Chorus: \x1cK  1";

test("the synth is read from the head of stat music's text, colour codes and all", () => {
  assert.equal(playingSynth(FLUID), "FluidSynth");
  assert.equal(playingSynth("OPL: some stats\n"), "OPL");
  assert.equal(playingSynth("\x1c[Gold]Timidity++: x"), "Timidity++");
  assert.equal(playingSynth("OPN: \n"), "OPN");
  assert.equal(playingSynth("No MIDI device in use."), null);
  assert.equal(playingSynth(undefined), null);
});

test("a song must play on the wanted synth, and FluidSynth with a soundfont", () => {
  assert.deepEqual(judgeSong(FLUID, "FluidSynth", "x"), []);
  assert.deepEqual(judgeSong("OPL: s", "FluidSynth", "x"), ["x played on OPL, not FluidSynth"]);
  assert.deepEqual(judgeSong("No song playing", "FluidSynth", "x"), ["x played on nothing, not FluidSynth"]);
  assert.deepEqual(judgeSong("FluidSynth: FluidSynth is invalid", "FluidSynth", "x"), ["x opened FluidSynth with no soundfont loaded"]);
});

test("a fresh config reads FluidSynth's device and the Nuked core back", () => {
  assert.deepEqual(judgeDefaults('"snd_mididevice" is "-5"\n"opl_core" is "3"\n'), []);
  assert.deepEqual(judgeDefaults('"snd_mididevice" is "-3"\n"opl_core" is "0"\n'),
    ["snd_mididevice defaulted to -3, not -5 (FluidSynth)", "opl_core defaulted to 0, not 3 (Nuked OPL3)"]);
});

test("a device that will not open must say so through ZMusic and leave FluidSynth playing", () => {
  const line = "Unable to create WildMidi MIDI device. Falling back to FluidSynth\n";
  assert.deepEqual(judgeFallback(line, FLUID), []);
  assert.deepEqual(judgeFallback("", FLUID), ["no line said WildMidi fell back to FluidSynth"]);
  assert.deepEqual(judgeFallback(line, "OPL: s"), ["WildMidi with no patches played on OPL, not FluidSynth"]);
});

test("every synth checked is one the device list offers, named as stat music names it", () => {
  assert.deepEqual(DEVICES.map((d) => d.synth), ["OPL", "ADL", "OPN", "Timidity++"]);
  for (const d of DEVICES) assert.ok(d.id <= -2 && d.id >= -8 && d.id !== -5 && d.id !== -6, d.synth);
});

test("the song is one track of forty notes, its length in its header, in the pk3's music folder", () => {
  const midi = songMidi();
  assert.equal(midi.subarray(0, 4).toString("latin1"), "MThd");
  assert.equal(midi.subarray(14, 18).toString("latin1"), "MTrk");
  assert.equal(midi.readUInt32BE(18), midi.length - 22);
  assert.equal(midi.length - 22, 40 * 8 + 4);
  assert.ok(buildMidiDefaultPk3().toString("latin1").includes(`music/${SONG}.mid`));
});
