// [Doruk-Aksoy] Instant replay on the backend: exit 0 when, after a few seconds of Freedoom MAP01, fua_clip saves an H.264 MP4 of at least MIN_SECONDS into the launch's own user folder (never the player's videos), on Vulkan and, in the suite's OpenGL pass, on OpenGL.
//
// usage:  node scenarios/replayclip.mjs [port]
import fs from "node:fs";
import path from "node:path";
import { runScenarioIfMain, compareEachLaunch } from "../src/template.mjs";
import { wad } from "../src/udmf.mjs";
import { readEngineLog } from "../src/netplay.mjs";
import * as cap from "../src/capture.mjs";

export const MIN_SECONDS = 2;
// [Doruk-Aksoy] Seconds of play before the clip is asked for, and how long its encoder may take to say it saved.
export const PLAY_TICS = 35 * 5;
export const SAVE_WAIT_MS = 30000;

// [Doruk-Aksoy] The boxes of an MP4 at one level, from start to end, as { type, start, end } with start at the box's body.
export function mp4Boxes(buf, start = 0, end = buf.length) {
  const out = [];
  for (let p = start; p + 8 <= end;) {
    let size = buf.readUInt32BE(p);
    const type = buf.toString("latin1", p + 4, p + 8);
    let body = p + 8;
    if (size === 1 && p + 16 <= end) { size = Number(buf.readBigUInt64BE(p + 8)); body = p + 16; }
    if (size === 0) size = end - p;
    if (size < body - p || p + size > end) break;
    out.push({ type, start: body, end: p + size });
    p += size;
  }
  return out;
}

// [Doruk-Aksoy] What a clip holds: its brand, whether a track is H.264 (avc1), and the movie's length in seconds from mvhd.
export function mp4Facts(buf) {
  const top = mp4Boxes(buf);
  const ftyp = top.find((b) => b.type === "ftyp");
  const moov = top.find((b) => b.type === "moov");
  const mvhd = moov && mp4Boxes(buf, moov.start, moov.end).find((b) => b.type === "mvhd");
  let seconds = 0;
  if (mvhd) {
    const v1 = buf[mvhd.start] === 1;
    const scale = buf.readUInt32BE(mvhd.start + (v1 ? 20 : 12));
    const length = v1 ? Number(buf.readBigUInt64BE(mvhd.start + 24)) : buf.readUInt32BE(mvhd.start + 16);
    seconds = scale ? length / scale : 0;
  }
  return { brand: ftyp ? buf.toString("latin1", ftyp.start, ftyp.start + 4) : null, h264: buf.includes(Buffer.from("avc1", "latin1")), seconds };
}

// [Doruk-Aksoy] The path the engine said it saved a clip to, the last such line of its log.
export function savedClipPath(log) {
  const all = [...String(log).matchAll(/Saved replay clip: ([^\r\n]+)/g)];
  return all.length ? all[all.length - 1][1].trim() : null;
}

// [Doruk-Aksoy] What the engine prints for fua_clip when it was built without FFmpeg, and so without instant replay.
export const NO_FFMPEG = /Instant replay was not built into this binary/;

// [Doruk-Aksoy] What is wrong with a saved clip: none said (naming a build without FFmpeg when its log says so), outside the launch's own folder, or not a playable H.264 MP4 of MIN_SECONDS.
export function judgeClip(saved, userDir, facts, log = "") {
  if (!saved && NO_FFMPEG.test(log)) return ["this binary was built without FFmpeg, so instant replay is compiled out: configure it with FFmpeg, as windows_build.ps1 does"];
  if (!saved) return ["the engine never said it saved a clip"];
  const faults = [];
  if (!path.resolve(saved).toLowerCase().startsWith(path.resolve(userDir).toLowerCase())) faults.push(`it saved to ${saved}, outside the launch's user folder ${userDir}`);
  if (!facts) return [...faults, `${saved} is not there`];
  if (!facts.h264) faults.push("it holds no H.264 track");
  if (facts.seconds < MIN_SECONDS) faults.push(`it lasts ${facts.seconds.toFixed(2)} s, under ${MIN_SECONDS}`);
  return faults;
}

export async function judgeLaunch(c, inst, label) {
  await c.rpc("sim.resume", {}).catch(() => {});
  await cap.exec(c, "cl_fua_replay 1", { quietMs: 100 });
  await cap.waitTics(c, PLAY_TICS);
  await cap.exec(c, "fua_clip", { quietMs: 200 });
  let saved = null;
  for (const until = Date.now() + SAVE_WAIT_MS; !saved && Date.now() < until; await cap.sleep(250)) saved = savedClipPath(readEngineLog(inst));
  const userDir = path.join(path.dirname(inst.log || ""), "profile");
  const facts = saved && fs.existsSync(saved) ? mp4Facts(fs.readFileSync(saved)) : null;
  const faults = judgeClip(saved, userDir, facts, saved ? "" : readEngineLog(inst));
  return faults.length ? { line: `FAIL ${label}: ${faults.join("; ")}`, failed: 1 }
    : { line: `PASS ${label}: a ${facts.seconds.toFixed(1)} s H.264 clip (${facts.brand}) saved in the launch's own folder`, failed: 0 };
}

export const SIDES = [{ name: "vk" }];

runScenarioIfMain(import.meta.url, () => ({ name: "replayclip", wad: wad([]), maps: ["MAP01"], sides: SIDES, judgeLaunch }), compareEachLaunch);
