// [Doruk-Aksoy] UDMF sidedef part colours (uppercolor_, lowercolor_, coloradd_, useowncolors_, useowncoloradd_, nogradient_, flipgradient_ and clampgradient_ on top, mid and bottom) over a sector's wall colours, UZDoom against ours: exit 0 when every wall part matches UZDoom's.
//
// usage:  node scenarios/udmfsidecolors.mjs [port]
import { UdmfMap, wad, mapLumps } from "../src/udmf.mjs";
import { runScenarioIfMain, UZDOOM_VS_OURS } from "../src/template.mjs";
import { bayX, slopeKeys, spanBox } from "./udmfcolors.mjs";

const BAY = 256, DEPTH = 576, HEIGHT = 192, STAND = 64;
const ROOM = { heightfloor: 0, heightceiling: HEIGHT, texturefloor: "FLOOR4_8", textureceiling: "CEIL3_5", lightlevel: 192 };
const WALL = "STARTAN2";

// [Doruk-Aksoy] Each bay's block stands across its north half, its south face a two-sided line whose outer side shows an upper, a middle and a lower.
const INSET = 32, FACE_Y = 384, BACK_Y = 448, BLOCK_FLOOR = 40, BLOCK_CEILING = 136;
const BLOCK = { ...ROOM, heightfloor: BLOCK_FLOOR, heightceiling: BLOCK_CEILING };
const PARTS = { texturetop: WALL, texturemiddle: WALL, texturebottom: WALL };

const GRADIENTS = { uppercolor_top: 0xff8000, lowercolor_top: 0x0080ff, uppercolor_mid: 0x80ff40, lowercolor_mid: 0xff40c0,
  uppercolor_bottom: 0xffff00, lowercolor_bottom: 0x4000ff };
const SECTOR_GRADIENT = { color_walltop: 0xff2000, color_wallbottom: 0x2040ff };

// [Doruk-Aksoy] West to east: plain; each part's own gradient over the whole sector's height; the same clamped to each part; a sector gradient flipped, clamped and turned off; own and the sector's adds; a part colour left unset; colours set then turned off; and a clamp under a sloping back ceiling.
export const BAYS = [
  { room: {}, side: {} },
  { room: {}, side: GRADIENTS },
  { room: {}, side: { ...GRADIENTS, clampgradient_top: true, clampgradient_mid: true, clampgradient_bottom: true } },
  { room: SECTOR_GRADIENT, side: { flipgradient_top: true, clampgradient_mid: true, nogradient_bottom: true } },
  { room: { ...SECTOR_GRADIENT, coloradd_walls: 0x300000 }, side: { coloradd_top: 0x003040, useowncoloradd_top: true, coloradd_mid: 0x003040,
    useowncoloradd_bottom: true } },
  { room: {}, side: { uppercolor_mid: 0x40ff80, lowercolor_top: 0xff8000, useowncolors_bottom: true } },
  { room: {}, side: { uppercolor_top: 0xff8000, lowercolor_top: 0x0080ff, useowncolors_top: false, uppercolor_mid: 0xff0000,
    lowercolor_mid: 0x00ff00, nogradient_mid: true, flipgradient_mid: true } },
  { room: {}, block: { plane: "ceiling", height: BLOCK_CEILING, rise: 1 / 6 }, side: { ...GRADIENTS, clampgradient_top: true, clampgradient_mid: true } },
];

// [Doruk-Aksoy] Every bay a room of its own, so a sector's colours reach only the bay that sets them.
export function buildMap() {
  const m = new UdmfMap();
  const blocks = [];
  BAYS.forEach(({ room, block }, i) => {
    const r = m.room(bayX(i), 0, bayX(i) + BAY, DEPTH, { ...ROOM, ...room }, () => ({ side: { texturemiddle: WALL } }));
    blocks.push([i, r, block ? slopeKeys(i, block) : {}]);
  });
  for (const [i, r, slope] of blocks)
    m.block(bayX(i) + INSET, FACE_Y, bayX(i) + BAY - INSET, BACK_Y, { ...BLOCK, ...slope }, r,
      (edge) => (edge === "south" ? { ...PARTS, ...BAYS[i].side } : PARTS));
  m.thing({ x: BAY / 2, y: STAND, angle: 90, type: 1 });
  return m;
}

export function buildUdmfSideColorsWad() {
  return wad(mapLumps("MAP01", buildMap()));
}

export const VANTAGES = BAYS.map((_, i) => ({ name: `bay${i}`, at: { x: bayX(i) + BAY / 2, y: STAND, z: 0, angle: 90, pitch: 0 } }));

// [Doruk-Aksoy] Each part of the face where it stands everywhere along it, the sloping ceiling's (120 to 152) taken at its extremes.
const FACE_DEPTH = FACE_Y - STAND, HALF = BAY / 2 - INSET - 8;
const partBoxes = (ceilingLow, ceilingHigh) => ({
  top: spanBox(-HALF, HALF, ceilingHigh, HEIGHT, FACE_DEPTH),
  mid: spanBox(-HALF, HALF, BLOCK_FLOOR, ceilingLow, FACE_DEPTH),
  bottom: spanBox(-HALF, HALF, 0, BLOCK_FLOOR, FACE_DEPTH),
});
export const PART_BOXES = partBoxes(BLOCK_CEILING, BLOCK_CEILING);
export const SLOPED_PART_BOXES = partBoxes(BLOCK_CEILING - 16, BLOCK_CEILING + 16);

// [Doruk-Aksoy] Per 16-pixel blocks, as udmfcolors judges its walls: a wall 2 pixels a texel reads 1 per 4 from the sub-texel offset alone, and a wrong colour tens.
const CEILING = 1, WALL_BLOCK = 16;

export const BOXES = { MAP01: Object.fromEntries(BAYS.flatMap(({ block }, i) =>
  Object.entries(block ? SLOPED_PART_BOXES : PART_BOXES).map(([part, box]) => [`${part}${i}`, { vantage: `bay${i}`, box, ceiling: CEILING, block: WALL_BLOCK }]))) };

export const SIDES = UZDOOM_VS_OURS;

runScenarioIfMain(import.meta.url, () => ({ name: "udmfsidecolors", wad: buildUdmfSideColorsWad(), maps: ["MAP01"],
  vantages: VANTAGES, boxes: BOXES, sides: SIDES }));
