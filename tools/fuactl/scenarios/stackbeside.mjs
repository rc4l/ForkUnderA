// [Doruk-Aksoy] A stacked ceiling seen from a room outside it, with a pillar upstairs between the shifted eye and the stack, UZDoom against ours: exit 0 when the pillar, which stands beside the stack, is not drawn over the view through it.
//
// usage:  node scenarios/stackbeside.mjs [port]
import { UdmfMap, wad, mapLumps } from "../src/udmf.mjs";
import { runScenarioIfMain } from "../src/template.mjs";
import { THING } from "../src/doomnums.mjs";

const STACK_TID = 7, DX = 4096;

// [Doruk-Aksoy] A plain room opening north onto a yard stacked onto the northern of two rooms upstairs, whose southern one, over the plain room, holds the pillar.
export function buildStackBesideWad() {
  const m = new UdmfMap(), wall = { texturemiddle: "STARTAN2" }, up = { texturemiddle: "BRICK1" };
  const low = { heightfloor: 0, heightceiling: 128, texturefloor: "FLOOR4_8", textureceiling: "CEIL3_5", lightlevel: 160 };
  const high = { heightfloor: 128, heightceiling: 640, texturefloor: "FLOOR4_8", textureceiling: "F_SKY1", lightlevel: 255 };
  const pair = (x, look, side, floor) => {
    const south = m.sector({ ...look, heightfloor: floor }), north = m.sector({ ...look });
    m.wall(x, 0, x, 512, south, side);
    m.wall(x, 512, x, 1280, north, side);
    m.wall(x, 1280, x + 1024, 1280, north, side);
    m.wall(x + 1024, 1280, x + 1024, 512, north, side);
    m.wall(x + 1024, 512, x + 1024, 0, south, side);
    m.wall(x + 1024, 0, x, 0, south, side);
    m.opening(x, 512, x + 1024, 512, north, south, {}, { texturebottom: "STONE2" });
    return { south, north };
  };
  pair(0, low, wall, 0);
  // [Doruk-Aksoy] Its floor well below the stack, so the pillar's foot stands in the line of sight that rises through the ceiling.
  const { south } = pair(DX, high, up, -64);
  m.block(DX + 448, 320, DX + 576, 384, { ...high, heightfloor: -64, heightceiling: -64, textureceiling: "CEIL3_5" }, south, () => ({ texturetop: "COMPBLUE" }));
  m.thing({ x: 512, y: 1200, angle: 0, type: THING.LowerStackLookOnly, id: STACK_TID });
  m.thing({ x: DX + 512, y: 1200, angle: 0, type: THING.UpperStackLookOnly, id: STACK_TID });
  m.thing({ x: 512, y: 128, angle: 90, type: 1 });
  return wad(mapLumps("MAP01", m));
}

// [Doruk-Aksoy] From the plain room under the pillar's foot, and from the yard itself, where the eye is inside the stack and sees all of it.
export const VANTAGES = [
  { name: "outside", at: { x: 512, y: 128, z: 0, angle: 90, pitch: 0 } },
  { name: "inside", at: { x: 512, y: 640, z: 0, angle: 90, pitch: -25 } },
];

export const BOXES = { MAP01: {
  stack: { box: [0.35, 0.35, 0.65, 0.42], ceiling: 2, vantage: "outside" },
  over: { box: [0.2, 0.1, 0.8, 0.5], ceiling: 2, vantage: "inside" },
} };

runScenarioIfMain(import.meta.url, () => ({ name: "stackbeside", wad: buildStackBesideWad(), maps: ["MAP01"], vantages: VANTAGES, boxes: BOXES }));
