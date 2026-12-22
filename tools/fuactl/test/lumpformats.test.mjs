import test from "node:test";
import assert from "node:assert/strict";
import zlib from "node:zlib";
import { pngPasses, encodePNG16, anmOps, encodeAnm, encodeHexenStartup, encodeNotch } from "../src/lumpformats.mjs";

// [Doruk-Aksoy] A PNG's chunks by type, each chunk's data.
function chunks(png) {
  const out = {};
  for (let at = 8; at < png.length;) {
    const len = png.readUInt32BE(at);
    const type = png.toString("ascii", at + 4, at + 8);
    (out[type] = out[type] || []).push(png.subarray(at + 8, at + 8 + len));
    at += 12 + len;
  }
  return out;
}

// [Doruk-Aksoy] The pixels the ops draw, decoded as animlib's RunSkipDump decoder reads them.
function runOps(ops, size) {
  const out = new Array(size).fill(0);
  let s = 0, d = 0;
  for (;;) {
    let count = ops[s++];
    if (count === 0) { const n = ops[s], c = ops[s + 1]; s += 2; for (let i = 0; i < n; i++) out[d++] = c; continue; }
    if (!(count & 0x80)) { for (let i = 0; i < count; i++) out[d++] = ops[s++]; continue; }
    if ((count &= 0x7f) > 0) { d += count; continue; }
    const big = ops.readUInt16LE(s); s += 2;
    if (big === 0) return out;
    throw new Error(`unexpected long op ${big}`);
  }
}

test("pngPasses lists every pixel once, seven Adam7 passes when interlaced", () => {
  const plain = pngPasses(5, 3, false);
  assert.equal(plain.length, 1);
  assert.deepEqual(plain[0][1], [[0, 1], [1, 1], [2, 1], [3, 1], [4, 1]]);
  const passes = pngPasses(9, 9, true);
  assert.equal(passes.length, 7);
  assert.deepEqual(passes[0], [[[0, 0], [8, 0]], [[0, 8], [8, 8]]]);
  assert.equal(passes.flat(2).length, 81);
  assert.deepEqual(pngPasses(1, 1, true).map((p) => p.length), [1, 0, 0, 0, 0, 0, 0]);
});

test("encodePNG16 writes 16-bit IHDR, tRNS, grAb and big-endian rows", () => {
  const png = encodePNG16({ width: 2, height: 1, colorType: 2, samples: [0x0102, 0x0304, 0x0506, 0xa0b0, 0xc0d0, 0xe0f0],
    trns: [1, 2, 3], grab: [-5, 7] });
  const c = chunks(png);
  assert.deepEqual([...c.IHDR[0].subarray(8)], [16, 2, 0, 0, 0]);
  assert.deepEqual([...c.tRNS[0]], [0, 1, 0, 2, 0, 3]);
  assert.equal(c.grAb[0].readInt32BE(0), -5);
  assert.equal(c.grAb[0].readInt32BE(4), 7);
  assert.deepEqual([...zlib.inflateSync(c.IDAT[0])], [0, 1, 2, 3, 4, 5, 6, 0xa0, 0xb0, 0xc0, 0xd0, 0xe0, 0xf0]);
  assert.ok(c.IEND);
});

test("encodePNG16 writes an interlaced picture pass by pass", () => {
  const samples = [...Array(4 * 2).keys()];   // 2x2 grey and alpha
  const c = chunks(encodePNG16({ width: 2, height: 2, colorType: 4, samples, interlace: true }));
  assert.equal(c.IHDR[0][12], 1);
  // [Doruk-Aksoy] Pass 1 holds (0,0), pass 6 (1,0), pass 7 row 1.
  assert.deepEqual([...zlib.inflateSync(c.IDAT[0])],
    [0, 0, 0, 0, 1, 0, 0, 2, 0, 3, 0, 0, 4, 0, 5, 0, 6, 0, 7]);
});

test("encodePNG16 refuses a palette and a wrong sample count", () => {
  assert.throws(() => encodePNG16({ width: 1, height: 1, colorType: 3, samples: [0] }), /colour type 3/);
  assert.throws(() => encodePNG16({ width: 2, height: 1, colorType: 0, samples: [0] }), /expected 2/);
});

test("anmOps runs repeats, copies the rest and ends on the stop sign", () => {
  const pixels = [5, 5, 5, 5, 1, 2, 3, 3, 9, 9, 9];
  const ops = anmOps(pixels);
  assert.deepEqual([...ops], [0, 4, 5, 4, 1, 2, 3, 3, 0, 3, 9, 0x80, 0, 0]);
  assert.deepEqual(runOps(ops, pixels.length), pixels);
  const long = [...Array(600).keys()].map((i) => i & 255);
  assert.deepEqual(runOps(anmOps(long), long.length), long);
  assert.deepEqual(runOps(anmOps(new Array(600).fill(7)), 600), new Array(600).fill(7));
});

test("encodeAnm lays out header, BGR palette, page table and record as animlib reads them", () => {
  const indices = new Array(320 * 200).fill(0).map((_, i) => (i >> 6) & 255);
  const palette = [...Array(256).keys()].map((i) => [i, 255 - i, i >> 1]);
  const anm = encodeAnm(indices, palette);
  assert.equal(anm.toString("ascii", 0, 4), "LPF ");
  assert.equal(anm.readUInt16LE(6), 1);
  assert.equal(anm.readUInt32LE(8), 1);
  assert.deepEqual([...anm.subarray(256 + 10 * 4, 256 + 10 * 4 + 3)], [5, 245, 10]);
  const recordLength = anm.readUInt16LE(1284);
  assert.equal(anm.readUInt16LE(0xb00 + 4), recordLength);
  assert.equal(anm.length, 0xb00 + 10 + recordLength);
  assert.deepEqual(runOps(anm.subarray(0xb00 + 14), indices.length), indices);
  assert.throws(() => encodeAnm([1, 2], palette), /320x200/);
});

test("encodeHexenStartup keeps the palette and splits each index over four planes", () => {
  const indices = new Array(640 * 480).fill(0);
  indices[0] = 9;
  indices[9] = 6;
  const pal = new Array(16).fill(0).map((_, i) => [i, 2 * i, 63 - i]);
  const lump = encodeHexenStartup(pal, indices);
  const plane = 80 * 480;
  assert.equal(lump.length, 153648);
  assert.deepEqual([...lump.subarray(3, 6)], [1, 2, 62]);
  assert.equal(lump[48], 0x80);              // plane 1, pixel 0
  assert.equal(lump[48 + 3 * plane], 0x80);  // plane 4, pixel 0
  assert.equal(lump[48 + plane + 1], 0x40);  // plane 2, pixel 9
  assert.equal(lump[48 + 2 * plane + 1], 0x40);
  assert.equal(lump[48 + 1], 0);
  assert.throws(() => encodeHexenStartup(pal, [1]), /640x480/);
});

test("encodeNotch packs two indices a byte, the left one high", () => {
  assert.deepEqual([...encodeNotch([1, 2, 15, 0])], [0x12, 0xf0]);
});
