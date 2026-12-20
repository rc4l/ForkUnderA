import { COLOURS } from "../uzdoom/flipparity.mjs";

// [Doruk-Aksoy] A w by h image of grey with each box [x0, y0, x1, y1, [tl, tr, bl, br]] filled by quarter.
export function image(w, h, boxes) {
  const data = Buffer.alloc(w * h * 4, 128);
  for (const [x0, y0, x1, y1, q] of boxes)
    for (let y = y0; y < y1; y++)
      for (let x = x0; x < x1; x++) {
        const c = COLOURS[q[(y < (y0 + y1) / 2 ? 0 : 2) + (x < (x0 + x1) / 2 ? 0 : 1)]];
        data.set([...c, 255], (y * w + x) * 4);
      }
  return { w, h, data, channels: 4 };
}
