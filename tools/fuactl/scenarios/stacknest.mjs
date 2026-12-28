// [Doruk-Aksoy] Three rooms stacked in a column, each ceiling opening onto the room above, UZDoom against ours: exit 0 when looking up from the bottom room shows the middle room and, through its ceiling, the sky-lit top room, as UZDoom's stack portals nest.
//
// usage:  node scenarios/stacknest.mjs [port]
import { UdmfMap, wad, mapLumps } from "../src/udmf.mjs";
import { runScenarioIfMain } from "../src/template.mjs";
import { THING } from "../src/doomnums.mjs";

// [Doruk-Aksoy] Each room sits this far east of the one below it, as stackedRooms' upper room does.
export const DX = 4096;
// [Doruk-Aksoy] The two stacks' anchor tids: bottom to middle, middle to top.
export const TIDS = [7, 8];
export const ROOMS = [
  { heightfloor: 0, heightceiling: 128, texturefloor: "FLOOR4_8", textureceiling: "CEIL3_5", lightlevel: 128, wall: "STARTAN2" },
  { heightfloor: 128, heightceiling: 256, texturefloor: "FLOOR0_1", textureceiling: "CEIL5_1", lightlevel: 192, wall: "STARG3" },
  { heightfloor: 256, heightceiling: 640, texturefloor: "FLOOR4_8", textureceiling: "F_SKY1", lightlevel: 255, wall: "COMPBLUE" },
];

export function buildStackNestMap() {
  const m = new UdmfMap();
  ROOMS.forEach(({ wall, ...sector }, i) => m.room(i * DX, 0, i * DX + 512, 512, sector, () => ({ side: { texturemiddle: wall } })));
  // [Doruk-Aksoy] Each pair's lower anchor in the room below and its upper one in the room above, off the eye's line.
  TIDS.forEach((tid, i) => {
    m.thing({ x: i * DX + 64 + 64 * i, y: 64, angle: 0, type: THING.LowerStackLookOnly, id: tid });
    m.thing({ x: (i + 1) * DX + 64, y: 64, angle: 0, type: THING.UpperStackLookOnly, id: tid });
  });
  m.thing({ x: 256, y: 96, angle: 90, type: 1 });
  return m;
}

export function buildStackNestWad() {
  return wad(mapLumps("MAP01", buildStackNestMap()));
}

// [Doruk-Aksoy] Looking up from the bottom room, steep enough that the middle room's ceiling and the top room beyond it fill the frame's top.
export const VANTAGES = [
  { name: "up-north", at: { x: 256, y: 96, z: 0, angle: 90, pitch: -45 } },
  { name: "up-steep", at: { x: 256, y: 128, z: 0, angle: 90, pitch: -70 } },
];
export const BOXES = { MAP01: { through: { box: [0.0, 0.05, 1.0, 0.4], ceiling: 3 } } };

runScenarioIfMain(import.meta.url, () => ({ name: "stacknest", wad: buildStackNestWad(), maps: ["MAP01"], vantages: VANTAGES, boxes: BOXES }));
