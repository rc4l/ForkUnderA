// [Doruk-Aksoy] UDMF sector material colours (color_* and coloradd_*) on walls, flats and a sprite, UZDoom against ours: exit 0 when every surface matches UZDoom's.
//
// usage:  node scenarios/udmfcolors.mjs [port]
import { UdmfMap, wad, mapLumps } from "../src/udmf.mjs";
import { runScenarioIfMain, UZDOOM_VS_OURS } from "../src/template.mjs";
import { SPECIAL } from "../src/doomnums.mjs";

const BAY = 256, GAP = 64, DEPTH = 384, HEIGHT = 128, STAND = 64;
const ROOM = { heightfloor: 0, heightceiling: HEIGHT, texturefloor: "FLOOR4_8", textureceiling: "CEIL3_5", lightlevel: 192 };
const WALL = "STARTAN2", COLUMN = 48;

// [Doruk-Aksoy] One closed bay per set of keys, west to east, the first plain so its match shows the frames agree before any colour does.
export const BAYS = [
  {},
  { color_floor: 0xff4040, color_ceiling: 0x4060ff },
  { color_walltop: 0xff8000, color_wallbottom: 0x0080ff },
  { color_walltop: 0x80ff80, color_wallbottom: 0x80ff80, coloradd_walls: 0x300000 },
  { coloradd_floor: 0x003050, coloradd_ceiling: 0x500000 },
  { color_sprites: 0xff6000, coloradd_sprites: 0x000040 },
  { color_walltop: 0xff8000, color_wallbottom: 0x0080ff },
  { color_walltop: 0xff8000, color_wallbottom: 0x0080ff },
  { coloradd_floor: 0x300000, coloradd_walls: 0x003000 },
];

// [Doruk-Aksoy] The gradient bays again under a ceiling and over a floor sloping eastward along the north wall, so the wall's span changes along it and UZDoom's gradient, worked out at each corner, parts from one worked out at each pixel.
export const SLOPES = { 6: { plane: "ceiling", height: 160, rise: 0.75 }, 7: { plane: "floor", height: 0, rise: 0.25 } };

// [Doruk-Aksoy] A bay under a Transfer_Heights surface at 64, which the eye at 41 is below, so it draws its control sector's material colours over its own adds as UZDoom's CopyColors has it.
export const TRANSFERS = { 8: { tag: 108, control: { heightfloor: 64, heightceiling: 512, color_floor: 0x40ff40, color_ceiling: 0xff40ff,
  color_walltop: 0xffff00, color_wallbottom: 0x00ffff, color_sprites: 0x8080ff } } };

export const bayX = (i) => i * (BAY + GAP);

// [Doruk-Aksoy] A plane height + rise * (x - the bay's middle) as UDMF's a*x + b*y + c*z + d = 0, its unit normal into the bay (stackslope's form).
export function slopeKeys(i, { plane, height, rise }) {
  const mid = bayX(i) + BAY / 2, k = Math.hypot(rise, 1), up = plane === "floor" ? 1 : -1;
  return { [`height${plane}`]: height, [`${plane}plane_a`]: (-up * rise) / k, [`${plane}plane_b`]: 0, [`${plane}plane_c`]: up / k,
    [`${plane}plane_d`]: (up * (rise * mid - height)) / k };
}

// [Doruk-Aksoy] Every bay a room of its own with a tech column near its north-west corner, so a colour cannot reach a bay that does not set it.
export function buildMap() {
  const m = new UdmfMap();
  BAYS.forEach((keys, i) => {
    const slope = SLOPES[i] ? slopeKeys(i, SLOPES[i]) : {};
    const transfer = TRANSFERS[i];
    m.room(bayX(i), 0, bayX(i) + BAY, DEPTH, { ...ROOM, ...slope, ...keys, ...(transfer ? { id: transfer.tag } : {}) }, () => ({ side: { texturemiddle: WALL } }));
    if (transfer) m.room(bayX(i), -384, bayX(i) + 128, -256, { ...ROOM, ...transfer.control }, (edge) => ({ side: { texturemiddle: WALL },
      line: edge === "west" ? { special: SPECIAL.Transfer_Heights, arg0: transfer.tag } : {} }));
    m.thing({ x: bayX(i) + 48, y: DEPTH - 96, angle: 270, type: COLUMN });
  });
  m.thing({ x: BAY / 2, y: STAND, angle: 90, type: 1 });
  return m;
}

export function buildUdmfColorsWad() {
  return wad(mapLumps("MAP01", buildMap()));
}

// [Doruk-Aksoy] Each bay faced north from near its south wall, level.
export const VANTAGES = BAYS.map((_, i) => ({ name: `bay${i}`, at: { x: bayX(i) + BAY / 2, y: STAND, z: 0, angle: 90, pitch: 0 } }));

// [Doruk-Aksoy] Where a point `across` units aside and `up` units over the eye, `depth` ahead, lands in a 1280 by 720 frame (texturetransforms' measure).
const EYE = 41;
export const screenAt = (across, up, depth) => [0.5 + (across * 480) / (depth * 1280), 0.5 - (up * 576) / (depth * 720)];

// [Doruk-Aksoy] A box on a span square on to the eye, across0 to across1 and z0 to z1 at depth, pulled in a little so a pixel of framing never reads as a mismatch.
export function spanBox(across0, across1, z0, z1, depth) {
  const [u0, v0] = screenAt(across0, z1 - EYE, depth), [u1, v1] = screenAt(across1, z0 - EYE, depth);
  const padU = (u1 - u0) * 0.08, padV = (v1 - v0) * 0.12;
  return [u0 + padU, v0 + padV, u1 - padU, v1 - padV].map((f) => Math.round(f * 1000) / 1000);
}

// [Doruk-Aksoy] The north wall east of the column, the column's middle, and a patch of floor and of ceiling between eye and wall.
const WALL_DEPTH = DEPTH - STAND, COLUMN_DEPTH = DEPTH - 96 - STAND, COLUMN_ACROSS = 48 - BAY / 2;
export const WALL_BOX = spanBox(-16, BAY / 2 - 16, 0, HEIGHT, WALL_DEPTH);
export const COLUMN_BOX = spanBox(COLUMN_ACROSS - 6, COLUMN_ACROSS + 6, 24, 96, COLUMN_DEPTH);
export const FLOOR_BOX = [0.45, 0.76, 0.6, 0.92], CEILING_BOX = [0.45, 0.08, 0.6, 0.24];

// [Doruk-Aksoy] Per 4-pixel blocks, as texturetransforms judges a texture: a missing colour reads tens; a wall 2 pixels a texel, its texels' edges on pixel edges, by 16, where both builds read 1 per 4 from the sub-texel offset alone.
const CEILING = 1, BLOCK = 4, WALL_BLOCK = 16;
const judged = (vantage, box, block = BLOCK) => ({ vantage, box, ceiling: CEILING, block });

// [Doruk-Aksoy] A sloped bay's wall where it stands everywhere along the box: under the ceiling's lowest, 64, and over the floor's highest, 32.
export const SLOPED_WALL_BOXES = { 6: spanBox(-16, BAY / 2 - 16, 0, 56, WALL_DEPTH), 7: spanBox(-16, BAY / 2 - 16, 40, HEIGHT - 8, WALL_DEPTH),
  8: spanBox(-16, BAY / 2 - 16, 0, 64, WALL_DEPTH) };

export const BOXES = { MAP01: Object.fromEntries(BAYS.flatMap((_, i) => [
  [`wall${i}`, judged(`bay${i}`, SLOPED_WALL_BOXES[i] || WALL_BOX, WALL_BLOCK)],
  [`column${i}`, judged(`bay${i}`, COLUMN_BOX)],
  [`floor${i}`, judged(`bay${i}`, FLOOR_BOX)],
  [`ceiling${i}`, judged(`bay${i}`, CEILING_BOX)],
])) };

export const SIDES = UZDOOM_VS_OURS;

runScenarioIfMain(import.meta.url, () => ({ name: "udmfcolors", wad: buildUdmfColorsWad(), maps: ["MAP01"],
  vantages: VANTAGES, boxes: BOXES, sides: SIDES }));
