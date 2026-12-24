// [Doruk-Aksoy] UDMF noskywalls (line and sector) and drawfullheight on a pillar standing taller than its courtyard's sky, UZDoom against ours: exit 0 when every bay shows the pillar cut at the sky, or standing through it, as UZDoom shows it.
//
// usage:  node scenarios/udmfskywalls.mjs [port]
import { UdmfMap, wad, mapLumps } from "../src/udmf.mjs";
import { runScenarioIfMain, UZDOOM_VS_OURS } from "../src/template.mjs";
import { screenAt } from "./texturetransforms.mjs";

const BAY = 512, DEPTH = 1280, SKY = 96, PILLAR = 256, WALL = "STARTAN2";
const PILLAR_Y = [896, 1024], PILLAR_HALF = 64, VIEW_Y = 256, EYE = 41;

// [Doruk-Aksoy] One bay per case, west to east: the pillar's lines and its sector carry the keys.
export const BAYS = [
  { name: "plain" },
  { name: "linenosky", line: { noskywalls: true } },
  { name: "sectornosky", sector: { noskywalls: true } },
  { name: "fullheight", line: { drawfullheight: true } },
  { name: "both", line: { noskywalls: true, drawfullheight: true } },
];

// [Doruk-Aksoy] Bays side by side behind one-sided walls, each a sky courtyard with a closed pillar rising above the sky's height.
export function buildMap() {
  const m = new UdmfMap();
  BAYS.forEach((bay, i) => {
    const x0 = i * BAY;
    const yard = m.room(x0, 0, x0 + BAY, DEPTH, { heightfloor: 0, heightceiling: SKY, texturefloor: "FLOOR4_8",
      textureceiling: "F_SKY1", lightlevel: 192 }, () => ({ side: { texturemiddle: "BROWN1" } }));
    const cx = x0 + BAY / 2;
    m.block(cx - PILLAR_HALF, PILLAR_Y[0], cx + PILLAR_HALF, PILLAR_Y[1],
      { heightfloor: PILLAR, heightceiling: PILLAR, texturefloor: "FLOOR4_8", textureceiling: "CEIL3_5", lightlevel: 192, ...bay.sector },
      yard, () => ({ texturebottom: WALL }), () => ({}), () => bay.line || {});
  });
  m.thing({ x: BAY / 2, y: VIEW_Y, angle: 90, type: 1 });
  return m;
}

export function buildUdmfSkyWallsWad() {
  return wad(mapLumps("MAP01", buildMap()));
}

// [Doruk-Aksoy] Each bay's pillar faced from the courtyard's south.
export const VANTAGES = BAYS.map((bay, i) => ({ name: bay.name, at: { x: i * BAY + BAY / 2, y: VIEW_Y, z: 0, angle: 90, pitch: 0 } }));

// [Doruk-Aksoy] The pillar's face above the sky's height, where the cases differ, and below it, where every one draws the lower.
function faceBox(z0, z1) {
  const depth = PILLAR_Y[0] - VIEW_Y;
  const [u0, v0] = screenAt(-PILLAR_HALF, z1 - EYE, depth), [u1, v1] = screenAt(PILLAR_HALF, z0 - EYE, depth);
  const padU = (u1 - u0) * 0.1, padV = (v1 - v0) * 0.1;
  return [u0 + padU, v0 + padV, u1 - padU, v1 - padV].map((f) => Math.round(f * 1000) / 1000);
}

// [Doruk-Aksoy] The lower below the sky sits a fraction of a texel off UZDoom's (up to 1.15 per 4 pixels, 0.55 per 16), so it is judged per 16; the face above the sky is sky or pillar, and per 4 reads 0.20 at most where a wrong one reads 2.8 or more.
const CEILING = 1, ABOVE_BLOCK = 4, BELOW_BLOCK = 16;
export const BOXES = { MAP01: Object.fromEntries(BAYS.flatMap((bay) => [
  [`${bay.name}_above`, { vantage: bay.name, box: faceBox(SKY, PILLAR), ceiling: CEILING, block: ABOVE_BLOCK }],
  [`${bay.name}_below`, { vantage: bay.name, box: faceBox(0, SKY), ceiling: CEILING, block: BELOW_BLOCK }],
])) };

export const SIDES = UZDOOM_VS_OURS;

runScenarioIfMain(import.meta.url, () => ({ name: "udmfskywalls", wad: buildUdmfSkyWallsWad(), maps: ["MAP01"],
  vantages: VANTAGES, boxes: BOXES, sides: SIDES }));
