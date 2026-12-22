// [Doruk-Aksoy] UDMF wall texture offsets and scales (fractional and negative, on each part) and flat rotation, panning and scale (fractional and negative), UZDoom against ours: exit 0 when every wall part and flat matches UZDoom's.
//
// usage:  node scenarios/texturetransforms.mjs [port]
import { UdmfMap, wad, mapLumps } from "../src/udmf.mjs";
import { runScenarioIfMain, UZDOOM_VS_OURS } from "../src/template.mjs";

const SEG = 256, COUNT = 6, WIDTH = SEG * COUNT, DEPTH = 1536, HEIGHT = 256;
const ROOM = { heightfloor: 0, heightceiling: HEIGHT, texturefloor: "FLOOR4_8", textureceiling: "CEIL3_5", lightlevel: 224 };
const WALL = "STARTAN2";
// [Doruk-Aksoy] The steps' raised floor and lowered ceiling, so each shows a lower and an upper.
const STEP_FLOOR = 64, STEP_CEILING = 192, STEP_Y = [64, 192];
// [Doruk-Aksoy] The floors' row, pits looked into from their south edge, and the ceilings' row north of it, looked up at from below, so every vantage stands on a floor.
const FLOOR_Y = [576, 800], CEILING_Y = [976, 1200], PIT = -256;

// [Doruk-Aksoy] The north wall's six middles, west to east; a 128-wide texture at 0.6 or 1.5 is drawn at a width a third of a texel past a whole one.
export const MIDS = [
  { scalex_mid: 0.6, scaley_mid: 0.6 },
  { scalex_mid: 1.5, scaley_mid: 1.5, offsetx_mid: 10.5, offsety_mid: 3.25 },
  { scalex_mid: -1 },
  { scalex_mid: -0.6, scaley_mid: -1.5 },
  { offsetx_mid: 0.5, offsety_mid: 0.75 },
  { scalex_mid: 2, scaley_mid: 0.75, offsetx_mid: -7.25 },
];

// [Doruk-Aksoy] The south steps' uppers and lowers, west to east, the same kinds of values on the other two parts.
export const STEPS = [
  { scalex_top: 0.6, scaley_top: 1.5, scalex_bottom: 1.5, scaley_bottom: 0.6 },
  { scalex_top: -1, offsetx_top: 4.5, scalex_bottom: -0.6, offsety_bottom: 2.25 },
  { offsetx_top: 0.5, offsety_top: 0.25, offsetx_bottom: 0.75, offsety_bottom: 0.5 },
  { scaley_top: -1, scalex_bottom: 2, scaley_bottom: -1.5 },
  { scalex_top: 0.75, scaley_top: 0.75, offsetx_top: -3.5, scalex_bottom: 0.3, scaley_bottom: 0.3 },
  { scalex_top: 1.5, offsety_top: -6.75, scalex_bottom: -1.5, scaley_bottom: 1.5 },
];

// [Doruk-Aksoy] Six flats, west to east, each one floor's transform and one ceiling's.
export const FLATS = [
  { rotation: 22.5 },
  { rotation: 33.3, xscale: 0.75 },
  { xpanning: 0.5, ypanning: 10.25 },
  { xscale: -1 },
  { yscale: -0.6, rotation: 45.5 },
  { xscale: 1.5, yscale: 0.6, xpanning: -3.75 },
];

export function flatKeys(t, plane) {
  return Object.fromEntries(Object.entries(t).map(([k, v]) => [`${k}${plane}`, v]));
}

// [Doruk-Aksoy] A 1536-unit square room: the six middles along its north wall, six steps along its south wall, and the floors' and ceilings' rows between.
export function buildMap() {
  const m = new UdmfMap();
  const room = m.sector(ROOM);
  MIDS.forEach((keys, i) => m.wall(i * SEG, DEPTH, (i + 1) * SEG, DEPTH, room, { texturemiddle: WALL, ...keys }));
  m.wall(WIDTH, DEPTH, WIDTH, 0, room, { texturemiddle: WALL });
  m.wall(WIDTH, 0, 0, 0, room, { texturemiddle: WALL });
  m.wall(0, 0, 0, DEPTH, room, { texturemiddle: WALL });
  const parts = { texturetop: WALL, texturebottom: WALL };
  STEPS.forEach((keys, i) => m.block(i * SEG + 32, STEP_Y[0], (i + 1) * SEG - 32, STEP_Y[1],
    { ...ROOM, heightfloor: STEP_FLOOR, heightceiling: STEP_CEILING }, room, (edge) => (edge === "north" ? { ...parts, ...keys } : parts)));
  FLATS.forEach((t, i) => {
    // [Doruk-Aksoy] Both sides of a pit's walls textured, or both engines close the untextured drop with the room's floor and no pit is seen.
    const pitWall = () => ({ texturebottom: WALL });
    m.block(i * SEG + 16, FLOOR_Y[0], (i + 1) * SEG - 16, FLOOR_Y[1], { ...ROOM, heightfloor: PIT, ...flatKeys(t, "floor") }, room, pitWall, pitWall);
    m.block(i * SEG + 16, CEILING_Y[0], (i + 1) * SEG - 16, CEILING_Y[1], { ...ROOM, ...flatKeys(t, "ceiling") }, room);
  });
  m.thing({ x: WIDTH / 2, y: 900, angle: 90, type: 1 });
  return m;
}

export function buildTextureTransformsWad() {
  return wad(mapLumps("MAP01", buildMap()));
}

// [Doruk-Aksoy] Where the middles and the steps are faced from, square on.
const MIDS_AT = { x: WIDTH / 2, y: 900 }, STEPS_AT = { x: WIDTH / 2, y: 860 };

// [Doruk-Aksoy] The middles and the steps face on, each floor down into its pit from the room floor at its south edge, and each ceiling straight up from below it.
export const VANTAGES = [
  { name: "mids", at: { ...MIDS_AT, z: 0, angle: 90, pitch: 0 } },
  { name: "steps", at: { ...STEPS_AT, z: 0, angle: 270, pitch: 0 } },
  ...FLATS.flatMap((_, i) => [
    { name: `floor${i}`, at: { x: i * SEG + SEG / 2, y: FLOOR_Y[0] - 8, z: 0, angle: 90, pitch: 55 } },
    { name: `ceiling${i}`, at: { x: i * SEG + SEG / 2, y: (CEILING_Y[0] + CEILING_Y[1]) / 2, z: 0, angle: 90, pitch: -89 } }]),
];

// [Doruk-Aksoy] Where a point `across` units aside and `up` units over the eye, `depth` ahead, lands in a 1280 by 720 frame (measured: 480 and 576 pixels at one unit per unit of depth).
const EYE = 41;
export const screenAt = (across, up, depth) => [0.5 + (across * 480) / (depth * 1280), 0.5 - (up * 576) / (depth * 720)];

// [Doruk-Aksoy] A box on a wall span square on to the eye, x0 to x1 and z0 to z1, pulled in a little so a pixel of framing never reads as a mismatch.
export function wallBox(x0, x1, z0, z1, depth, facingSouth = false) {
  const a = (x) => (facingSouth ? WIDTH / 2 - x : x - WIDTH / 2);
  const [u0, v0] = screenAt(Math.min(a(x0), a(x1)), z1 - EYE, depth), [u1, v1] = screenAt(Math.max(a(x0), a(x1)), z0 - EYE, depth);
  const padU = (u1 - u0) * 0.08, padV = (v1 - v0) * 0.12;
  return [u0 + padU, v0 + padV, u1 - padU, v1 - padV].map((f) => Math.round(f * 1000) / 1000);
}

// [Doruk-Aksoy] Per 4-pixel blocks, so a texel's drift shows; the fixed build reads 0.08 at most, a texel's rounding 3 or more.
const CEILING = 1, BLOCK = 4;
const judged = (vantage, box) => ({ vantage, box, ceiling: CEILING, block: BLOCK });

export const BOXES = { MAP01: {
  ...Object.fromEntries(MIDS.map((_, i) => [`mid${i}`, judged("mids", wallBox(i * SEG, (i + 1) * SEG, 0, HEIGHT, DEPTH - MIDS_AT.y))])),
  ...Object.fromEntries(STEPS.flatMap((_, i) => {
    const x0 = i * SEG + 32, x1 = (i + 1) * SEG - 32, depth = STEPS_AT.y - STEP_Y[1];
    return [[`top${i}`, judged("steps", wallBox(x0, x1, STEP_CEILING, HEIGHT, depth, true))],
      [`bottom${i}`, judged("steps", wallBox(x0, x1, 0, STEP_FLOOR, depth, true))]];
  })),
  // [Doruk-Aksoy] A pit's floor fills x 485 to 800 and y 335 to 545 of its frame (measured), a ceiling the frame's middle.
  ...Object.fromEntries(FLATS.flatMap((_, i) => [[`floor${i}`, judged(`floor${i}`, [0.4, 0.5, 0.6, 0.73])],
    [`ceiling${i}`, judged(`ceiling${i}`, [0.36, 0.3, 0.64, 0.7])]])),
} };

export const SIDES = UZDOOM_VS_OURS;

runScenarioIfMain(import.meta.url, () => ({ name: "texturetransforms", wad: buildTextureTransformsWad(), maps: ["MAP01"],
  vantages: VANTAGES, boxes: BOXES, sides: SIDES }));
