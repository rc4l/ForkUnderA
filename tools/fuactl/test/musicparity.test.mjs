import test from "node:test";
import assert from "node:assert/strict";
import { SYNTHS, PINS, RATE, SOUNDFONT_INI, buildMusicParityPk3, writeCommand, waveData, compareWaves } from "../uzdoom/musicparity.mjs";
import { readPk3 } from "../src/udmf.mjs";

// [Doruk-Aksoy] A RIFF WAVE holding `chunks` ([id, bytes]) after its fmt chunk.
function wav(...chunks) {
  const parts = [Buffer.from("WAVE", "latin1")];
  for (const [id, data] of [["fmt ", Buffer.alloc(16)], ...chunks]) {
    const head = Buffer.alloc(8);
    head.write(id, 0, "latin1");
    head.writeUInt32LE(data.length, 4);
    parts.push(head, data, Buffer.alloc(data.length & 1));
  }
  const body = Buffer.concat(parts);
  const riff = Buffer.alloc(8);
  riff.write("RIFF", 0, "latin1");
  riff.writeUInt32LE(body.length, 4);
  return Buffer.concat([riff, body]);
}

test("the pk3 holds a map and one copy of the song per synth, each named for its wave", () => {
  const names = readPk3(buildMusicParityPk3()).map((f) => f.name);
  assert.deepEqual(names, ["maps/MAP01.wad", ...SYNTHS.map((s) => `music/${s.lump}.mid`)]);
  assert.equal(new Set(SYNTHS.map((s) => s.lump)).size, SYNTHS.length);
});

test("each synth renders by writewave at the shared rate, by its own name", () => {
  assert.equal(writeCommand({ synth: "FluidSynth", lump: "zxfluid" }), `writewave zxfluid 0 ${RATE} FluidSynth`);
  assert.deepEqual(SYNTHS.map((s) => s.synth), ["OPL", "ADL", "OPN", "Timidity++", "FluidSynth"]);
  assert.equal(PINS.opl_core, 3);
});

// [Doruk-Aksoy] Both engines fall back to their first soundfont for writewave's synth name, so UZDoom must search only the repository's folder.
test("UZDoom searches only the repository's soundfont folder", () => {
  assert.match(SOUNDFONT_INI, /^\[SoundfontSearch\.Directories\]\nPath=[^\n\\]+\/tools\/soundfonts\n$/);
});

test("waveData finds the data chunk past others and refuses what is no WAV", () => {
  const samples = Buffer.from([1, 2, 3]);
  assert.deepEqual(waveData(wav(["LIST", Buffer.from([9])], ["data", samples])), samples);
  assert.equal(waveData(wav(["LIST", Buffer.alloc(4)])), null);
  assert.equal(waveData(Buffer.from("RIFF0000AVI ", "latin1")), null);
  assert.equal(waveData(Buffer.alloc(4)), null);
  assert.equal(waveData(null), null);
});

test("compareWaves says same, which side is missing or broken, or how much differs", () => {
  const a = wav(["data", Buffer.from([1, 2, 3, 4])]);
  assert.equal(compareWaves(a, a), "same");
  assert.equal(compareWaves(null, a), "ours wrote nothing");
  assert.equal(compareWaves(Buffer.from("junk"), a), "ours is no WAV");
  assert.equal(compareWaves(a, null), "UZDoom wrote nothing");
  assert.equal(compareWaves(a, Buffer.from("junk")), "UZDoom's is no WAV");
  assert.equal(compareWaves(a, wav(["data", Buffer.from([1, 2])])), "ours has 4 sample bytes, UZDoom's 2");
  assert.equal(compareWaves(a, wav(["data", Buffer.from([1, 9, 3, 9])])), "2 of 4 sample bytes differ");
});
