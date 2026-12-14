import { test } from "node:test";
import assert from "node:assert/strict";
import { songWav, songPlayer, judgeStep, buildMusicStreamPk3, SONG } from "../scenarios/musicstream.mjs";

test("the song is a 16-bit mono WAV whose sizes match its samples, in the pk3's music folder", () => {
  const w = songWav(1, 8000);
  assert.equal(w.subarray(0, 4).toString("latin1"), "RIFF");
  assert.equal(w.readUInt32LE(4), w.length - 8);
  assert.equal(w.readUInt16LE(22), 1);
  assert.equal(w.readUInt32LE(24), 8000);
  assert.equal(w.readUInt16LE(34), 16);
  assert.equal(w.readUInt32LE(40), 8000 * 2);
  assert.ok(buildMusicStreamPk3().toString("latin1").includes(`music/${SONG}.wav`));
});

test("the player is read from fua_musicstats' text, colour codes and all", () => {
  assert.equal(songPlayer("Stream decoders: \n"), "decoders");
  assert.equal(songPlayer("\x1c[Gold]Stream decoders: x"), "decoders");
  assert.equal(songPlayer("Rate: 44100 Hz\n"), "zmusic");
  assert.equal(songPlayer("No song playing\n"), null);
  assert.equal(songPlayer(""), null);
  assert.equal(songPlayer(undefined), null);
});

test("each step names who played the song when it was not the wanted one", () => {
  assert.deepEqual(judgeStep("Stream decoders: \n", "decoders", "x"), []);
  assert.deepEqual(judgeStep("No song playing\n", null, "x"), []);
  assert.deepEqual(judgeStep("Rate\n", "decoders", "x"), ["x: played by zmusic, not by decoders"]);
  assert.deepEqual(judgeStep("No song playing\n", "zmusic", "x"), ["x: nothing played, not by zmusic"]);
  assert.deepEqual(judgeStep("Stream decoders: \n", null, "x"), ["x: played by decoders, not silence"]);
});
