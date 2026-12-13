// [Doruk-Aksoy] A digital song ZMusic cannot open: exit 0 when a WAV song plays through ZMusic by default, through the sound system's own stream decoders when ZMusic is skipped (fua_music_nozmusic, as a browser build without libsndfile or mpg123 is), is kept rather than restarted when asked for again, and stops.
//
// usage:  node scenarios/musicstream.mjs
import { Buffer } from "node:buffer";
import { UdmfMap, wad, mapLumps, pk3 } from "../src/udmf.mjs";
import { runScenarioIfMain, compareEachLaunch } from "../src/template.mjs";
import * as cap from "../src/capture.mjs";

const ROOM = { heightfloor: 0, heightceiling: 256, texturefloor: "FLOOR4_8", textureceiling: "CEIL3_5", lightlevel: 192 };
export const SONG = "zxwave";

// [Doruk-Aksoy] A 16-bit mono WAV of `seconds` of a quiet 220 Hz tone, long enough that the stream fills its first buffers.
export function songWav(seconds = 3, rate = 22050) {
  const frames = seconds * rate;
  const data = Buffer.alloc(frames * 2);
  for (let i = 0; i < frames; i++) data.writeInt16LE(Math.round(Math.sin((2 * Math.PI * 220 * i) / rate) * 2000), i * 2);
  const head = Buffer.alloc(44);
  head.write("RIFF", 0, "latin1");
  head.writeUInt32LE(36 + data.length, 4);
  head.write("WAVEfmt ", 8, "latin1");
  head.writeUInt32LE(16, 16);
  head.writeUInt16LE(1, 20);
  head.writeUInt16LE(1, 22);
  head.writeUInt32LE(rate, 24);
  head.writeUInt32LE(rate * 2, 28);
  head.writeUInt16LE(2, 32);
  head.writeUInt16LE(16, 34);
  head.write("data", 36, "latin1");
  head.writeUInt32LE(data.length, 40);
  return Buffer.concat([head, data]);
}

export function buildMusicStreamPk3() {
  const m = new UdmfMap();
  m.room(0, 0, 512, 512, ROOM, () => ({ side: { texturemiddle: "STARTAN2" } }));
  m.thing({ x: 256, y: 64, angle: 90, type: 1 });
  return pk3([{ name: "maps/MAP01.wad", data: wad(mapLumps("MAP01", m)) }, { name: `music/${SONG}.wav`, data: songWav() }]);
}

// [Doruk-Aksoy] Who plays the song by fua_musicstats' text: "decoders", "zmusic", or null when nothing does.
export function songPlayer(stats) {
  const text = String(stats || "").replace(/\x1c(?:\[[^\]]*\]|.)/g, "");
  if (/^\s*Stream decoders: /m.test(text)) return "decoders";
  if (!text.trim() || /No song playing/.test(text)) return null;
  return "zmusic";
}

// [Doruk-Aksoy] What is wrong with one step: the song must be played by `want`, or by nothing when `want` is null.
export function judgeStep(stats, want, what) {
  const got = songPlayer(stats);
  if (got === want) return [];
  return [`${what}: ${got ? `played by ${got}` : "nothing played"}, not ${want ? `by ${want}` : "silence"}`];
}

// [Doruk-Aksoy] Audible only as far as opening the song needs: music at volume 0 is never opened.
export const SIDES = [{ name: "vk", launchCvars: { snd_musicvolume: 0.001 } }];

const stats = (c) => cap.exec(c, "fua_musicstats", { until: /\n/ });

export async function judgeLaunch(c, inst, label) {
  await cap.waitTics(c, 10);
  const faults = [];

  await cap.exec(c, `changemus ${SONG}`, { quietMs: 600 });
  faults.push(...judgeStep(await stats(c), "zmusic", "by default"));

  await cap.exec(c, "stopmus; fua_music_nozmusic 1", { quietMs: 300 });
  const started = await cap.exec(c, `changemus ${SONG}`, { quietMs: 600 });
  faults.push(...judgeStep(await stats(c), "decoders", "with ZMusic skipped"));
  if (/Unable to load/.test(started)) faults.push("with ZMusic skipped the console said the song could not load");

  const again = await cap.exec(c, `changemus ${SONG}`, { quietMs: 600 });
  faults.push(...judgeStep(await stats(c), "decoders", "asked for again"));
  if (/Unable to load/.test(again)) faults.push("asked for again it was opened anew and failed");

  await cap.exec(c, "stopmus", { quietMs: 300 });
  faults.push(...judgeStep(await stats(c), null, "after stopmus"));
  await cap.exec(c, "fua_music_nozmusic 0");

  if (faults.length) return { line: `FAIL ${label}: ${faults.join("; ")}`, failed: 1 };
  return { line: `PASS ${label}: a WAV song played through ZMusic, through the stream decoders with ZMusic skipped, kept playing when asked for again, and stopped`, failed: 0 };
}

runScenarioIfMain(import.meta.url, () => ({ name: "musicstream", wad: buildMusicStreamPk3(), maps: ["MAP01"], sides: SIDES, judgeLaunch }), compareEachLaunch);
