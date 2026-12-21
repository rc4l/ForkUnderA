// [rc4l] PNG reading, writing and comparison shared by `fuactl png`, the scenarios and their tests.
import fs from "node:fs";
import zlib from "node:zlib";

export function decodePNG(path) {
  return decodePNGBytes(fs.readFileSync(path));
}

// [rc4l] A PNG's size from its IHDR, which sits at a fixed offset, for any bit depth and with no decoding; null when the bytes are no PNG.
export function pngSize(head) {
  if (head.length < 24 || head.toString("latin1", 1, 4) !== "PNG") return null;
  return { width: head.readUInt32BE(16), height: head.readUInt32BE(20) };
}

// [Doruk-Aksoy] The chunk every PNG writer ends a file with: IEND, empty, and its fixed CRC.
const IEND = Buffer.from([0, 0, 0, 0, 0x49, 0x45, 0x4e, 0x44, 0xae, 0x42, 0x60, 0x82]);

// [Doruk-Aksoy] Whether a file holds a whole PNG, its signature first and IEND last, so one still being written reads as not there yet.
export function pngComplete(file) {
  let fd = null;
  try {
    fd = fs.openSync(file, "r");
    const size = fs.fstatSync(fd).size;
    if (size < 8 + IEND.length) return false;
    const head = Buffer.alloc(4), tail = Buffer.alloc(IEND.length);
    fs.readSync(fd, head, 0, 4, 0);
    fs.readSync(fd, tail, 0, IEND.length, size - IEND.length);
    return head.toString("latin1", 1, 4) === "PNG" && tail.equals(IEND);
  } catch {
    return false;
  } finally {
    if (fd !== null) fs.closeSync(fd);
  }
}

// [Doruk-Aksoy] Waits until file is a whole PNG, looking every pollMs; false once timeoutMs passes without one.
export async function waitForPng(file, { timeoutMs = 10000, pollMs = 150 } = {}) {
  const deadline = Date.now() + timeoutMs;
  for (;;) {
    if (pngComplete(file)) return true;
    if (Date.now() >= deadline) return false;
    await new Promise((resolve) => setTimeout(resolve, pollMs));
  }
}

// [rc4l] A PNG already in memory, such as a frame a browser page handed back.
export function decodePNGBytes(buf) {
  let p = 8, w = 0, h = 0, bitDepth = 0, colorType = 0;
  const idat = [];
  let palette = null;
  while (p < buf.length) {
    const len = buf.readUInt32BE(p);
    const type = buf.toString("ascii", p + 4, p + 8);
    const data = buf.subarray(p + 8, p + 8 + len);
    if (type === "IHDR") {
      w = data.readUInt32BE(0); h = data.readUInt32BE(4);
      bitDepth = data[8]; colorType = data[9];
    } else if (type === "PLTE") palette = data;
    else if (type === "IDAT") idat.push(data);
    else if (type === "IEND") break;
    p += 12 + len;
  }
  if (bitDepth !== 8) throw new Error(`unsupported bit depth ${bitDepth}`);
  const channels = { 0: 1, 2: 3, 3: 1, 4: 2, 6: 4 }[colorType];
  if (!channels) throw new Error(`unsupported color type ${colorType}`);

  const raw = zlib.inflateSync(Buffer.concat(idat));
  const stride = w * channels;
  const out = Buffer.alloc(h * stride);
  let prev = Buffer.alloc(stride);
  for (let y = 0; y < h; y++) {
    const filter = raw[y * (stride + 1)];
    const line = raw.subarray(y * (stride + 1) + 1, y * (stride + 1) + 1 + stride);
    const cur = Buffer.alloc(stride);
    for (let i = 0; i < stride; i++) {
      const a = i >= channels ? cur[i - channels] : 0;
      const b = prev[i];
      const c = i >= channels ? prev[i - channels] : 0;
      let v = line[i];
      if (filter === 1) v += a;
      else if (filter === 2) v += b;
      else if (filter === 3) v += (a + b) >> 1;
      else if (filter === 4) {
        const pp = a + b - c, pa = Math.abs(pp - a), pb = Math.abs(pp - b), pc = Math.abs(pp - c);
        v += (pa <= pb && pa <= pc) ? a : (pb <= pc ? b : c);
      }
      cur[i] = v & 0xff;
    }
    cur.copy(out, y * stride);
    prev = cur;
  }
  return { w, h, channels, palette, colorType, data: out };
}

// [rc4l] One pixel as RGB, whatever the colour type.
export function px(img, x, y) {
  const i = (y * img.w + x) * img.channels;
  if (img.colorType === 3) { const q = img.data[i] * 3; return [img.palette[q], img.palette[q + 1], img.palette[q + 2]]; }
  if (img.channels === 1 || img.channels === 2) { const v = img.data[i]; return [v, v, v]; }
  return [img.data[i], img.data[i + 1], img.data[i + 2]];
}

// [rc4l] The RGB at each [x, y] point, for reading a handful of pixels off several captures at once.
export function samplePoints(img, points) {
  return points.map(([x, y]) => px(img, x, y));
}

// [rc4l] Whether a capture holds nothing, every channel at most threshold: what a GL readback returns when another window covers it.
export function isBlankImage(img, threshold = 2) {
  for (let y = 0; y < img.h; y += 4)
    for (let x = 0; x < img.w; x += 4)
      if (px(img, x, y).some((c) => c > threshold)) return false;
  return true;
}

// [rc4l] Write an 8-bit RGB PNG, which is all this ever emits.
export function writePNG(path, w, h, rgb) {
  fs.writeFileSync(path, encodePNG(w, h, rgb));
}

// [rc4l] A box of an image (fractions x0,y0,x1,y1), scaled by zoom (below 1 shrinks it, to whole pixels) and brightened by gain.
export function cropImage(img, box, zoom = 4, gain = 1) {
  const x0 = Math.floor(box[0] * img.w), y0 = Math.floor(box[1] * img.h);
  const x1 = Math.ceil(box[2] * img.w),  y1 = Math.ceil(box[3] * img.h);
  const w = Math.max(1, Math.round((x1 - x0) * zoom)), h = Math.max(1, Math.round((y1 - y0) * zoom));
  const rgb = Buffer.alloc(w * h * 3);
  for (let y = 0; y < h; y++)
    for (let x = 0; x < w; x++) {
      const p = px(img, Math.min(x1 - 1, x0 + Math.floor(x / zoom)), Math.min(y1 - 1, y0 + Math.floor(y / zoom)));
      for (let c = 0; c < 3; c++) rgb[(y * w + x) * 3 + c] = Math.min(255, Math.round(p[c] * gain));
    }
  return { w, h, rgb, srcW: x1 - x0, srcH: y1 - y0 };
}

// [rc4l] A w by h image of one colour as RGB bytes.
export function solidRGB(w, h, rgb) {
  const out = Buffer.alloc(w * h * 3);
  for (let i = 0; i < w * h; i++) out.set(rgb, i * 3);
  return out;
}

// [rc4l] An n by n PNG of one colour, by default a sprite standing on its bottom middle.
export function solidPNG(rgb, n = 32, { grab = [n / 2, n] } = {}) {
  return encodePNG(n, n, solidRGB(n, n, rgb), { grab });
}

// [rc4l] An RGB image as PNG bytes, for a capture on disk or a graphic lump inside a template wad.
// [Doruk-Aksoy] With grab [x, y], ZDoom's grAb chunk gives a sprite its offsets, so it stands on its actor rather than hanging below it.
export function encodePNG(w, h, rgb, { grab = null } = {}) {
  const raw = Buffer.alloc((w * 3 + 1) * h);
  for (let y = 0; y < h; y++) {
    raw[y * (w * 3 + 1)] = 0;                                  // filter: none
    rgb.copy(raw, y * (w * 3 + 1) + 1, y * w * 3, (y + 1) * w * 3);
  }
  const chunk = pngChunk;
  const ihdr = Buffer.alloc(13);
  ihdr.writeUInt32BE(w, 0); ihdr.writeUInt32BE(h, 4);
  ihdr[8] = 8; ihdr[9] = 2; ihdr[10] = 0; ihdr[11] = 0; ihdr[12] = 0;
  const offsets = [];
  if (grab) { const g = Buffer.alloc(8); g.writeInt32BE(grab[0], 0); g.writeInt32BE(grab[1], 4); offsets.push(chunk("grAb", g)); }
  return Buffer.concat([
    Buffer.from([0x89, 0x50, 0x4e, 0x47, 0x0d, 0x0a, 0x1a, 0x0a]),
    chunk("IHDR", ihdr), ...offsets, chunk("IDAT", zlib.deflateSync(raw)), chunk("IEND", Buffer.alloc(0)),
  ]);
}

// [Doruk-Aksoy] One PNG chunk: its length, type, data and CRC.
export function pngChunk(type, data) {
  const len = Buffer.alloc(4); len.writeUInt32BE(data.length);
  const td = Buffer.concat([Buffer.from(type, "ascii"), data]);
  const crc = Buffer.alloc(4); crc.writeUInt32BE(crc32(td) >>> 0);
  return Buffer.concat([len, td, crc]);
}

let CRC_TABLE = null;
function crc32(buf) {
  if (!CRC_TABLE) {
    CRC_TABLE = new Int32Array(256);
    for (let n = 0; n < 256; n++) {
      let c = n;
      for (let k = 0; k < 8; k++) c = c & 1 ? 0xedb88320 ^ (c >>> 1) : c >>> 1;
      CRC_TABLE[n] = c;
    }
  }
  let c = 0xffffffff;
  for (let i = 0; i < buf.length; i++) c = CRC_TABLE[(c ^ buf[i]) & 0xff] ^ (c >>> 8);
  return c ^ 0xffffffff;
}

// [rc4l] Mean |d| over a box (fractions x0,y0,x1,y1) in block means, so sub-pixel framing between renderers averages out (block 1 is per pixel).
export function boxDiff(a, b, box, block = 16) {
  const d = blockDiffs(a, b, box, block);
  return d.reduce((s, v) => s + v, 0) / Math.max(d.length, 1);
}

// [rc4l] The largest block's |d| over a box, which a change confined to one corner of the frame cannot hide in the mean.
export function boxDiffMax(a, b, box, block = 16) {
  return blockDiffs(a, b, box, block).reduce((m, v) => Math.max(m, v), 0);
}

// [rc4l] Each block's mean |d| over a box, row by row.
export function blockDiffs(a, b, box, block = 16) {
  // [rc4l] Pixel coordinates passed by mistake made a box hundreds of frames wide, and the walk over it never came back.
  if (box.some((v) => !(v >= 0 && v <= 1))) throw new Error(`box is fractions of the frame, 0..1: ${box.join(",")}`);
  const x0 = Math.floor(box[0] * a.w), y0 = Math.floor(box[1] * a.h);
  const x1 = Math.ceil(box[2] * a.w), y1 = Math.ceil(box[3] * a.h);
  const mean = (img, bx, by) => {
    const s = [0, 0, 0];
    let n = 0;
    for (let y = by; y < Math.min(by + block, y1); y++) for (let x = bx; x < Math.min(bx + block, x1); x++) {
      const q = px(img, x, y);
      s[0] += q[0]; s[1] += q[1]; s[2] += q[2]; n++;
    }
    return s.map((v) => v / Math.max(n, 1));
  };
  const out = [];
  for (let by = y0; by < y1; by += block) for (let bx = x0; bx < x1; bx += block) {
    const ma = mean(a, bx, by), mb = mean(b, bx, by);
    out.push((Math.abs(ma[0] - mb[0]) + Math.abs(ma[1] - mb[1]) + Math.abs(ma[2] - mb[2])) / 3);
  }
  return out;
}

// [rc4l] A box of fractions' brightness ((r+g+b)/3) as its least, greatest and mean, and each channel's mean, since a colour cast is invisible in brightness.
export function boxStats(img, box) {
  if (box.some((v) => !(v >= 0 && v <= 1))) throw new Error(`box is fractions of the frame, 0..1: ${box.join(",")}`);
  const x0 = Math.floor(box[0] * img.w), y0 = Math.floor(box[1] * img.h);
  const x1 = Math.ceil(box[2] * img.w), y1 = Math.ceil(box[3] * img.h);
  let lo = 255, hi = 0, s = 0, n = 0;
  const rgb = [0, 0, 0];
  for (let y = y0; y < y1; y++) {
    for (let x = x0; x < x1; x++) {
      const q = px(img, x, y), v = (q[0] + q[1] + q[2]) / 3;
      lo = Math.min(lo, v); hi = Math.max(hi, v); s += v; n++;
      for (let c = 0; c < 3; c++) rgb[c] += q[c];
    }
  }
  const d = Math.max(n, 1);
  return { lo, hi, mean: s / d, r: rgb[0] / d, g: rgb[1] / d, b: rgb[2] / d };
}

// [rc4l] Files, then a box when the last four arguments are numbers (not merely when there are enough of them), else fallback.
export function filesAndBox(args, fallback = [0, 0, 1, 1]) {
  const last = String(args[args.length - 1]).split(",");
  if (args.length >= 2 && last.length === 4 && last.every((v) => v !== "" && Number.isFinite(Number(v)))) return { files: args.slice(0, -1), box: last.map(Number) };
  const tail = args.slice(-4).map(Number);
  const has = args.length >= 5 && tail.every((v) => Number.isFinite(v));
  return { files: has ? args.slice(0, -4) : args, box: has ? tail : fallback };
}

// [rc4l] A box of fractions given as one "x0,y0,x1,y1" or as four numbers, the way the rest of fuactl writes it, and the arguments after it.
export function boxArgs(args) {
  const comma = String(args[0]).split(",");
  return comma.length === 4 ? { box: comma.map(Number), rest: args.slice(1) } : { box: args.slice(0, 4).map(Number), rest: args.slice(4) };
}

// [rc4l] The mean brightness over a box of fractions, one number to follow across a burst of captures.
export function boxMean(img, box) { return boxStats(img, box).mean; }

// [rc4l] A frozen A/B: what switching the value changed, against the repeat of the first value, which is the noise floor.
export function abDiff(a, b, a2, box = [0, 0, 1, 1], block = 16) {
  return { changed: boxDiff(a, b, box, block), noise: boxDiff(a, a2, box, block) };
}
