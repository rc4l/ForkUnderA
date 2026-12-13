// [Doruk-Aksoy] What plays a MIDI song: exit 0 when the default device is FluidSynth with the bundled soundfont, a bad fluid_patchset still leaves it playing, the OPL synth defaults to Nuked OPL3, every synth ZMusic ships plays on its own, and a device that will not open hands the song to FluidSynth.
//
// usage:  node scenarios/mididefault.mjs
import { Buffer } from "node:buffer";
import { UdmfMap, wad, mapLumps, pk3 } from "../src/udmf.mjs";
import { runScenarioIfMain, compareEachLaunch } from "../src/template.mjs";
import * as cap from "../src/capture.mjs";

const ROOM = { heightfloor: 0, heightceiling: 256, texturefloor: "FLOOR4_8", textureceiling: "CEIL3_5", lightlevel: 192 };
export const SONG = "zxsong";

// [Doruk-Aksoy] A format 0 MIDI file of `notes` quarter notes at 120 bpm, long enough that the streamer plays it rather than dropping it as too short to fill its first buffers.
export function songMidi(notes = 40) {
  const events = [];
  for (let i = 0; i < notes; i++) events.push(0x00, 0x90, 0x3c + (i % 12), 0x40, 0x60, 0x80, 0x3c + (i % 12), 0x00);
  events.push(0x00, 0xff, 0x2f, 0x00);
  const body = Buffer.from(events);
  const header = Buffer.from([0x4d, 0x54, 0x68, 0x64, 0, 0, 0, 6, 0, 0, 0, 1, 0, 96]);
  const length = Buffer.alloc(4);
  length.writeUInt32BE(body.length);
  return Buffer.concat([header, Buffer.from("MTrk", "latin1"), length, body]);
}

export function buildMidiDefaultPk3() {
  const m = new UdmfMap();
  m.room(0, 0, 512, 512, ROOM, () => ({ side: { texturemiddle: "STARTAN2" } }));
  m.thing({ x: 256, y: 64, angle: 90, type: 1 });
  return pk3([{ name: "maps/MAP01.wad", data: wad(mapLumps("MAP01", m)) }, { name: `music/${SONG}.mid`, data: songMidi() }]);
}

// [Doruk-Aksoy] The synth stat music's text leads with, or null when no MIDI device is in use.
export function playingSynth(text) {
  const m = /^\s*(?:\x1c.)?([A-Za-z+ ]+?): /m.exec(String(text || "").replace(/\x1c(?:\[[^\]]*\]|.)/g, ""));
  return m ? m[1] : null;
}

// [Doruk-Aksoy] What is wrong with one song's start: it must play on `want`, and FluidSynth must have a soundfont loaded.
export function judgeSong(stats, want, what) {
  const synth = playingSynth(stats);
  if (synth !== want) return [`${what} played on ${synth || "nothing"}, not ${want}`];
  if (/FluidSynth is invalid/.test(stats)) return [`${what} opened FluidSynth with no soundfont loaded`];
  return [];
}

// [Doruk-Aksoy] What is wrong with the defaults a fresh config reads back.
export function judgeDefaults(text) {
  const faults = [];
  const device = cap.echoedCvar(text, "snd_mididevice");
  const core = cap.echoedCvar(text, "opl_core");
  if (device !== "-5") faults.push(`snd_mididevice defaulted to ${device}, not -5 (FluidSynth)`);
  if (core !== "3") faults.push(`opl_core defaulted to ${core}, not 3 (Nuked OPL3)`);
  return faults;
}

// [Doruk-Aksoy] What is wrong with a failed device's start: ZMusic must say it fell back, and FluidSynth must be playing.
export function judgeFallback(started, stats) {
  const faults = judgeSong(stats, "FluidSynth", "WildMidi with no patches");
  if (!/Unable to create WildMidi MIDI device\. Falling back to FluidSynth/.test(started)) faults.push("no line said WildMidi fell back to FluidSynth");
  return faults;
}

// [Doruk-Aksoy] The snd_mididevice IDs of the synths that play from what every build ships, each with the name stat music gives it.
export const DEVICES = [
  { id: -3, synth: "OPL" },
  { id: -7, synth: "ADL" },
  { id: -8, synth: "OPN" },
  { id: -2, synth: "Timidity++" },
];

// [Doruk-Aksoy] A patch set by this name is on no machine, so WildMidi cannot open.
export const MISSING_PATCHES = "fua_no_such_patches.cfg";

// [Doruk-Aksoy] Audible only as far as opening the song needs: music at volume 0 is never opened.
export const SIDES = [{ name: "vk", launchCvars: { snd_musicvolume: 0.001 } }];

// [Doruk-Aksoy] The song started again after `setup` runs with nothing playing, so a changed setting is read when its device is made.
async function restartSong(c, setup = "") {
  await cap.exec(c, "stopmus");
  const set = setup ? await cap.exec(c, setup, { quietMs: 300 }) : "";
  const started = set + await cap.exec(c, `changemus ${SONG}`, { quietMs: 600 });
  return { started, stats: await cap.exec(c, "fua_musicstats", { until: /\n/ }) };
}

export async function judgeLaunch(c, inst, label) {
  await cap.waitTics(c, 10);
  const faults = judgeDefaults(await cap.exec(c, "snd_mididevice; opl_core"));

  faults.push(...judgeSong((await restartSong(c)).stats, "FluidSynth", "the default device"));

  faults.push(...judgeSong((await restartSong(c, "fluid_patchset fua_no_such_font.sf2")).stats, "FluidSynth", "a fluid_patchset that does not exist"));
  await cap.exec(c, "fluid_patchset GeneralUser-GS");

  for (const { id, synth } of DEVICES) {
    faults.push(...judgeSong((await restartSong(c, `snd_mididevice ${id}`)).stats, synth, `snd_mididevice ${id}`));
  }

  const { started, stats } = await restartSong(c, `wildmidi_config ${MISSING_PATCHES}; snd_mididevice -6`);
  faults.push(...judgeFallback(started, stats));
  await cap.exec(c, "stopmus; wildmidi_config \"\"; snd_mididevice -5");

  if (faults.length) return { line: `FAIL ${label}: ${faults.join("; ")}`, failed: 1 };
  return { line: `PASS ${label}: FluidSynth played by default and behind a missing fluid_patchset, opl_core is Nuked OPL3, ${DEVICES.map((d) => d.synth).join(", ")} each played, and a WildMidi with no patches fell back to FluidSynth`, failed: 0 };
}

runScenarioIfMain(import.meta.url, () => ({ name: "mididefault", wad: buildMidiDefaultPk3(), maps: ["MAP01"], sides: SIDES, judgeLaunch }), compareEachLaunch);
