// [Doruk-Aksoy] Picture lumps in the formats features/image-formats loads, written from pixels for template wads: 16-bit PNG, ANM and Hexen's and Strife's startup lumps.
import zlib from "node:zlib";
import { pngChunk } from "./pngcore.mjs";

// [Doruk-Aksoy] Samples a pixel takes in each PNG colour type the 16-bit encoder writes.
export const PNG_CHANNELS = { 0: 1, 2: 3, 4: 2, 6: 4 };

// [Doruk-Aksoy] Adam7's passes: first column and row, then the step between columns and between rows.
export const ADAM7 = [[0, 0, 8, 8], [4, 0, 8, 8], [0, 4, 4, 8], [2, 0, 4, 4], [0, 2, 2, 4], [1, 0, 2, 2], [0, 1, 1, 2]];

// [Doruk-Aksoy] The pixels of each Adam7 pass in the order the file stores them, as [x, y] rows; one pass of every row when not interlaced.
export function pngPasses(width, height, interlace) {
  const passes = interlace ? ADAM7 : [[0, 0, 1, 1]];
  return passes.map(([x0, y0, dx, dy]) => {
    const rows = [];
    for (let y = y0; y < height; y += dy) {
      const row = [];
      for (let x = x0; x < width; x += dx) row.push([x, y]);
      if (row.length) rows.push(row);
    }
    return rows;
  });
}

// [Doruk-Aksoy] A 16-bit PNG: `samples` row-major with each pixel's channels together, `trns` the tRNS key's samples, `grab` its offsets.
export function encodePNG16({ width, height, colorType, samples, interlace = false, trns = null, grab = null }) {
  const channels = PNG_CHANNELS[colorType];
  if (!channels) throw new Error(`no 16-bit PNG of colour type ${colorType}`);
  if (samples.length !== width * height * channels) throw new Error(`expected ${width * height * channels} samples, got ${samples.length}`);
  const parts = [];
  for (const rows of pngPasses(width, height, interlace)) {
    for (const row of rows) {
      const bytes = Buffer.alloc(1 + row.length * channels * 2);   // filter none
      row.forEach(([x, y], i) => {
        for (let c = 0; c < channels; c++) bytes.writeUInt16BE(samples[(y * width + x) * channels + c], 1 + (i * channels + c) * 2);
      });
      parts.push(bytes);
    }
  }
  const ihdr = Buffer.alloc(13);
  ihdr.writeUInt32BE(width, 0);
  ihdr.writeUInt32BE(height, 4);
  ihdr[8] = 16;
  ihdr[9] = colorType;
  ihdr[12] = interlace ? 1 : 0;
  const chunks = [pngChunk("IHDR", ihdr)];
  if (grab) {
    const g = Buffer.alloc(8);
    g.writeInt32BE(grab[0], 0);
    g.writeInt32BE(grab[1], 4);
    chunks.push(pngChunk("grAb", g));
  }
  if (trns) {
    const t = Buffer.alloc(trns.length * 2);
    trns.forEach((v, i) => t.writeUInt16BE(v, i * 2));
    chunks.push(pngChunk("tRNS", t));
  }
  chunks.push(pngChunk("IDAT", zlib.deflateSync(Buffer.concat(parts))), pngChunk("IEND", Buffer.alloc(0)));
  return Buffer.concat([Buffer.from([0x89, 0x50, 0x4e, 0x47, 0x0d, 0x0a, 0x1a, 0x0a]), ...chunks]);
}

// [Doruk-Aksoy] RunSkipDump ops drawing `indices`: short runs of three or more, short copies of the rest, then the long stop sign.
export function anmOps(indices) {
  const ops = [];
  let i = 0;
  while (i < indices.length) {
    let run = 1;
    while (i + run < indices.length && run < 255 && indices[i + run] === indices[i]) run++;
    if (run >= 3) {
      ops.push(0, run, indices[i]);
      i += run;
      continue;
    }
    let n = 0;
    while (i + n < indices.length && n < 127) {
      const v = indices[i + n];
      if (i + n + 2 < indices.length && indices[i + n + 1] === v && indices[i + n + 2] === v) break;
      n++;
    }
    ops.push(n, ...indices.slice(i, i + n));
    i += n;
  }
  ops.push(0x80, 0, 0);
  return Buffer.from(ops);
}

// [Doruk-Aksoy] A one-frame Deluxe Paint Animation of 320x200 palette `indices`, `palette` 256 [r, g, b] entries.
export function encodeAnm(indices, palette) {
  if (indices.length !== 320 * 200) throw new Error("an ANM frame is 320x200");
  const record = Buffer.concat([Buffer.alloc(4), anmOps(indices)]);   // a record's head, no extra bytes
  const file = Buffer.alloc(0xb00 + 8 + 2);
  file.write("LPF ", 0, "ascii");
  file.writeUInt16LE(256, 4);       // maxLps
  file.writeUInt16LE(1, 6);         // nLps
  file.writeUInt32LE(1, 8);         // nRecords
  file.writeUInt16LE(256, 12);      // maxRecsPerLp
  file.writeUInt16LE(1280, 14);     // lpfTableOffset
  file.write("ANIM", 16, "ascii");
  file.writeUInt16LE(320, 20);
  file.writeUInt16LE(200, 22);
  file[29] = 1;                     // CompressionType: RunSkipDump
  file[31] = 1;                     // bitmaptype: 320x200
  file.writeUInt32LE(1, 64);        // nFrames
  file.writeUInt16LE(18, 68);       // framesPerSecond
  palette.forEach(([r, g, b], i) => {
    file[256 + i * 4] = b;
    file[256 + i * 4 + 1] = g;
    file[256 + i * 4 + 2] = r;
  });
  for (const at of [1280, 0xb00]) {  // the page table's entry, and its copy at the page's head
    file.writeUInt16LE(0, at);
    file.writeUInt16LE(1, at + 2);
    file.writeUInt16LE(record.length, at + 4);
  }
  file.writeUInt16LE(record.length, 0xb00 + 8);
  return Buffer.concat([file, record]);
}

// [Doruk-Aksoy] Hexen's STARTUP: sixteen 6-bit [r, g, b] entries, then the 640x480 `indices` (0-15) in four bit planes.
export function encodeHexenStartup(palette16, indices) {
  if (indices.length !== 640 * 480) throw new Error("STARTUP is 640x480");
  const plane = 640 / 8 * 480;
  const out = Buffer.alloc(48 + plane * 4);
  palette16.forEach(([r, g, b], i) => { out[i * 3] = r; out[i * 3 + 1] = g; out[i * 3 + 2] = b; });
  for (let p = 0; p < indices.length; p++) {
    for (let k = 0; k < 4; k++) if (indices[p] & (1 << k)) out[48 + k * plane + (p >> 3)] |= 0x80 >> (p & 7);
  }
  return out;
}

// [Doruk-Aksoy] A NOTCH or NETNOTCH: two of STARTUP's colours a byte, the left one high.
export function encodeNotch(indices) {
  const out = Buffer.alloc(indices.length / 2);
  for (let i = 0; i < out.length; i++) out[i] = (indices[i * 2] << 4) | (indices[i * 2 + 1] & 15);
  return out;
}
