import { test } from "node:test";
import assert from "node:assert/strict";
import { mp4Boxes, mp4Facts, savedClipPath, judgeClip, MIN_SECONDS } from "../scenarios/replayclip.mjs";
import { judgeTimers, timerReadings, TIMERS, MAX_MS } from "../scenarios/gputimers.mjs";

const box = (type, body) => { const h = Buffer.alloc(8); h.writeUInt32BE(8 + body.length, 0); h.write(type, 4, "latin1"); return Buffer.concat([h, body]); };
const mvhd0 = (scale, length) => { const b = Buffer.alloc(20); b.writeUInt32BE(scale, 12); b.writeUInt32BE(length, 16); return box("mvhd", b); };
const mvhd1 = (scale, length) => { const b = Buffer.alloc(32); b[0] = 1; b.writeUInt32BE(scale, 20); b.writeBigUInt64BE(BigInt(length), 24); return box("mvhd", b); };
const clip = (mvhd, track = "avc1") => Buffer.concat([box("ftyp", Buffer.from("isom0000", "latin1")), box("moov", Buffer.concat([mvhd, box("trak", Buffer.from(track, "latin1"))])), box("mdat", Buffer.alloc(16))]);

test("an MP4's boxes, brand, H.264 track and length are read, in either mvhd version", () => {
  assert.deepEqual(mp4Boxes(clip(mvhd0(1000, 3000))).map((b) => b.type), ["ftyp", "moov", "mdat"]);
  assert.deepEqual(mp4Facts(clip(mvhd0(1000, 3000))), { brand: "isom", h264: true, seconds: 3 });
  assert.deepEqual(mp4Facts(clip(mvhd1(600, 1500), "hvc1")), { brand: "isom", h264: false, seconds: 2.5 });
  assert.deepEqual(mp4Facts(Buffer.from("not a clip at all")), { brand: null, h264: false, seconds: 0 });
  assert.equal(mp4Facts(clip(mvhd0(0, 10))).seconds, 0);
  // [Doruk-Aksoy] A 64-bit size, a box running to the end, and a size past the end stop the walk where they should.
  const big = Buffer.alloc(16); big.writeUInt32BE(1, 0); big.write("free", 4, "latin1"); big.writeBigUInt64BE(16n, 8);
  assert.deepEqual(mp4Boxes(big).map((b) => [b.type, b.start, b.end]), [["free", 16, 16]]);
  const toEnd = Buffer.alloc(12); toEnd.write("mdat", 4, "latin1");
  assert.deepEqual(mp4Boxes(toEnd).map((b) => [b.type, b.end]), [["mdat", 12]]);
  const past = Buffer.alloc(8); past.writeUInt32BE(99, 0); past.write("moov", 4, "latin1");
  assert.deepEqual(mp4Boxes(past), []);
});

test("the clip a log says it saved is its last such line", () => {
  assert.equal(savedClipPath("Saving replay clip...\nSaved replay clip: C:\\run\\profile\\clips\\a.mp4\r\nSaved replay clip: C:\\run\\profile\\clips\\b.mp4\r\n"), "C:\\run\\profile\\clips\\b.mp4");
  assert.equal(savedClipPath("Replay clip failed (no footage buffered yet, or encoder error).\n"), null);
});

// [Doruk-Aksoy] Clips used to land in the player's videos, so one outside the launch's folder fails even when it plays.
test("a clip must be said, inside the launch's folder, H.264 and long enough", () => {
  const facts = { brand: "isom", h264: true, seconds: 4.9 };
  assert.deepEqual(judgeClip("C:/run/profile/clips/a.mp4", "C:/run/profile", facts), []);
  assert.deepEqual(judgeClip(null, "C:/run/profile", null), ["the engine never said it saved a clip"]);
  assert.deepEqual(judgeClip("C:/Users/p/Videos/ZandroX/a.mp4", "C:/run/profile", { ...facts, h264: false, seconds: 1 }),
    ["it saved to C:/Users/p/Videos/ZandroX/a.mp4, outside the launch's user folder C:/run/profile", "it holds no H.264 track", `it lasts 1.00 s, under ${MIN_SECONDS}`]);
  assert.deepEqual(judgeClip("C:/run/profile/clips/gone.mp4", "C:/run/profile", null), ["C:/run/profile/clips/gone.mp4 is not there"]);
});

// [Doruk-Aksoy] A build configured without FFmpeg read as a broken recorder, so its own log line names the cause.
test("a binary without FFmpeg is named as such, not as a recorder that never saved", () => {
  const log = "Instant replay was not built into this binary (no FFmpeg at build time).\n";
  assert.match(judgeClip(null, "C:/run/profile", null, log)[0], /^this binary was built without FFmpeg/);
  assert.deepEqual(judgeClip(null, "C:/run/profile", null, "some other line\n"), ["the engine never said it saved a clip"]);
});

test("the GPU timers must each read a finished time under the ceiling, the world inside its frame", () => {
  assert.deepEqual(TIMERS, ["gpu/frame_ms", "gpu/world_ms", "gpu/2d_ms"]);
  assert.deepEqual(judgeTimers({ "gpu/frame_ms": 1.2, "gpu/world_ms": 0.8, "gpu/2d_ms": 0.1 }), []);
  assert.deepEqual(judgeTimers({ "gpu/frame_ms": -1, "gpu/world_ms": NaN, "gpu/2d_ms": MAX_MS + 1 }),
    ["gpu/frame_ms reads -1, no finished time", "gpu/world_ms has no reading", `gpu/2d_ms reads ${(MAX_MS + 1).toFixed(2)} ms, past ${MAX_MS}`]);
  assert.deepEqual(judgeTimers({ "gpu/frame_ms": 1, "gpu/world_ms": 2, "gpu/2d_ms": 0.1 }), ["the world took 2.000 ms of a 1.000 ms frame"]);
  assert.deepEqual(judgeTimers({}), TIMERS.map((n) => `${n} has no reading`));
  // [Doruk-Aksoy] OpenGL's reading when its nested world query never recorded.
  assert.deepEqual(judgeTimers({ "gpu/frame_ms": 0.471, "gpu/world_ms": 0.0001, "gpu/2d_ms": 0.025 }), ["the world took 0.000 ms of a 0.471 ms frame, under 10% of it"]);
});

// [Doruk-Aksoy] One fua_stats reading gives every timer, so the world is never set against a frame read frames later.
test("the GPU timers are taken from one reading of the gpu/ counters", () => {
  const rows = [{ name: "gpu/frame_ms", last: 0.18 }, { name: "gpu/decals_ms", last: 0.01 }, { name: "gpu/world_ms", last: 0.16 }, { name: "gpu/2d_ms", last: 0.02 }];
  assert.deepEqual(timerReadings(rows), { "gpu/frame_ms": 0.18, "gpu/world_ms": 0.16, "gpu/2d_ms": 0.02 });
  assert.deepEqual(timerReadings([{ name: "gpu/frame_ms", last: 0.2 }]), { "gpu/frame_ms": 0.2, "gpu/world_ms": undefined, "gpu/2d_ms": undefined });
});
