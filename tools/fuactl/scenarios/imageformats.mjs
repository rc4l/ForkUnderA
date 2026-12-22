// [Doruk-Aksoy] 16-bit PNGs, an ANM and Hexen's and Strife's startup lumps as wall textures, UZDoom against ours: exit 0 when every box is under its ceiling.
//
// usage:  node scenarios/imageformats.mjs [port]
import { UdmfMap, wad, mapLumps } from "../src/udmf.mjs";
import { runScenarioIfMain } from "../src/template.mjs";
import { encodePNG, solidRGB } from "../src/pngcore.mjs";
import { encodePNG16, encodeAnm, encodeHexenStartup, encodeNotch } from "../src/lumpformats.mjs";

// [Doruk-Aksoy] A 64x64 16-bit picture: `pixel(x, y)` gives each pixel's samples, a low byte that changes per pixel so a decoder reading it shows.
function png16(colorType, pixel, extra = {}) {
  const samples = [];
  for (let y = 0; y < 64; y++) for (let x = 0; x < 64; x++) samples.push(...pixel(x, y));
  return encodePNG16({ width: 64, height: 64, colorType, samples, ...extra });
}
const noise = (x, y) => (x * 37 + y * 11) & 255;
const hi = (v, x, y) => ((v & 255) << 8) | noise(x, y);
const checker = (x, y) => ((x >> 3) + (y >> 3)) & 1;

// [Doruk-Aksoy] Keyed pictures alternate the key with a value one off in its low byte only, which a high-byte match would clear too.
const GREY_KEY = 0x8010;
const RGB_KEY = [0x1001, 0x6006, 0xc00c];

export function buildPictures() {
  const anm = new Array(320 * 200);
  for (let y = 0; y < 200; y++) for (let x = 0; x < 320; x++) anm[y * 320 + x] = ((x >> 4) * 13 + (y >> 3)) & 255;
  const anmPalette = [...Array(256).keys()].map((i) => [(i * 67) & 255, (i * 151) & 255, (i * 29 + 90) & 255]);
  const page = new Array(640 * 480);
  for (let y = 0; y < 480; y++) for (let x = 0; x < 640; x++) page[y * 640 + x] = ((x >> 5) + (y >> 4)) & 15;
  const pagePalette = [...Array(16).keys()].map((i) => [(i * 4) & 63, (63 - i * 3) & 63, (i * 11) & 63]);
  const notch = (w, h) => encodeNotch([...Array(w * h).keys()].map((i) => (i % w + Math.floor(i / w)) & 15));
  const raw = (w, h, f) => Buffer.from([...Array(w * h).keys()].map((i) => f(i % w, Math.floor(i / w)) & 255));
  return {
    P16RGB: png16(2, (x, y) => [hi(x * 4, x, y), hi(y * 4, x, y), hi((x ^ y) * 4, x, y)]),
    P16GREY: png16(0, (x, y) => [hi((x + y) * 2, x, y)]),
    P16RGBA: png16(6, (x, y) => [hi(255 - x * 4, x, y), hi(y * 4, x, y), hi(128, x, y), checker(x, y) ? 0 : 0xffff], { interlace: true }),
    P16GA: png16(4, (x, y) => [hi(x * 4, x, y), checker(x, y) ? 0x00ff : 0xff00]),
    P16GKEY: png16(0, (x, y) => [checker(x, y) ? GREY_KEY : GREY_KEY + 1], { trns: [GREY_KEY] }),
    P16RKEY: png16(2, (x, y) => (checker(x, y) ? RGB_KEY : [RGB_KEY[0] - 1, RGB_KEY[1], RGB_KEY[2]]), { trns: RGB_KEY }),
    ANMPIC: encodeAnm(anm, anmPalette),
    STARTUP: encodeHexenStartup(pagePalette, page),
    NOTCH: notch(16, 23),
    NETNOTCH: notch(4, 16),
    STARTUP0: raw(320, 200, (x, y) => y + (x >> 3)),
    STRTBOT: raw(48, 48, (x, y) => x * 5 + y),
    BRIGHT: encodePNG(64, 64, solidRGB(64, 64, [0, 200, 0])),
  };
}

// [Doruk-Aksoy] Each picture's room: the opaque ones on its north wall, the masked ones on a window before a green wall.
export const ROOMS = [
  ["P16RGB", "wall"], ["P16GREY", "wall"], ["P16RGBA", "window"], ["P16GA", "window"], ["P16GKEY", "window"],
  ["P16RKEY", "window"], ["ANMPIC", "wall"], ["STARTUP", "wall"], ["NOTCH", "wall"], ["NETNOTCH", "wall"],
  ["STARTUP0", "wall"], ["STRTBOT", "wall"],
];
const ROOM_STEP = 640;

export function buildImageFormatsWad() {
  const m = new UdmfMap();
  const props = { heightfloor: 0, heightceiling: 128, texturefloor: "FLOOR4_8", textureceiling: "CEIL3_5", lightlevel: 255 };
  ROOMS.forEach(([name, kind], i) => {
    const x0 = i * ROOM_STEP;
    const s = m.room(x0, 0, x0 + 512, 512, props, (edge) =>
      ({ side: { texturemiddle: edge === "north" ? (kind === "wall" ? name : "BRIGHT") : "BROWN1" } }));
    if (kind === "window") m.block(x0 + 128, 300, x0 + 384, 308, props, s, (edge) => (edge === "south" ? { texturemiddle: name } : {}));
  });
  m.thing({ x: 256, y: 40, angle: 90, type: 1 });
  const pictures = buildPictures();
  return wad([{ name: "TX_START", data: "" }, ...Object.entries(pictures).map(([name, data]) => ({ name, data })),
    { name: "TX_END", data: "" }, ...mapLumps("MAP01", m)]);
}

export const VANTAGES = ROOMS.map(([name], i) => ({ name, at: { x: i * ROOM_STEP + 256, y: 40, z: 0, angle: 90, pitch: 0 } }));

// [Doruk-Aksoy] The north wall from its room's door, or the window's strip of masked texture.
const WALL = [0.31, 0.36, 0.69, 0.56];
const WINDOW = [0.32, 0.24, 0.68, 0.42];
export const BOXES = { MAP01: Object.fromEntries(ROOMS.map(([name, kind]) =>
  [name, { vantage: name, box: kind === "wall" ? WALL : WINDOW, ceiling: 6 }])) };

runScenarioIfMain(import.meta.url, () => ({ name: "imageformats", wad: buildImageFormatsWad(), maps: ["MAP01"],
  vantages: VANTAGES, boxes: BOXES }));
