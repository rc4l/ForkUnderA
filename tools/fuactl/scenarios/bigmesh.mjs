// [Doruk-Aksoy] A level whose walls alone pass the 2,000,000 vertices the level mesh once stopped at, UZDoom against ours: exit 0 when the room at the end of the map, whose floor and ceiling are baked after every wall, is drawn whole.
//
// usage:  node scenarios/bigmesh.mjs [port]
import { UdmfMap, wad, mapLumps } from "../src/udmf.mjs";
import { runScenarioIfMain } from "../src/template.mjs";
import { SPECIAL } from "../src/doomnums.mjs";

const ROOM = { heightfloor: 0, heightceiling: 256, texturefloor: "FLOOR4_8", textureceiling: "CEIL3_5", lightlevel: 255 };
// [Doruk-Aksoy] The mesh's old end.
export const OLD_CAP = 2000000;
// [Doruk-Aksoy] Cells a side of the field, their size, and the 3D floors standing in every one of them.
export const FIELD = { cells: 100, size: 64, floors: 12, tag: 1 };
export const VIEW_X = 8192;

// [Doruk-Aksoy] The field: cells a step apart in height, every side textured in all three parts, and 3D floors of alternating light cutting each part into bands, so few lines bake many vertices; no line joins it to the room the player stands in.
export function buildBigMeshMap({ cells, size, floors, tag } = FIELD) {
  const m = new UdmfMap();
  const top = 32 + floors * 32;
  const cell = (i, j) => ((i + j) % 2 ? { heightfloor: 8, heightceiling: top - 8 } : { heightfloor: 0, heightceiling: top });
  const ids = Array.from({ length: cells }, (_, i) => Array.from({ length: cells }, (_, j) => m.sector({ ...ROOM, ...cell(i, j), id: tag })));
  const side = { texturetop: "STARTAN2", texturebottom: "STARTAN2", texturemiddle: "MIDGRATE" }, line = { wrapmidtex: true };
  for (let i = 0; i < cells; i++) {
    for (let j = 0; j < cells; j++) {
      const x0 = i * size, y0 = j * size, x1 = x0 + size, y1 = y0 + size, s = ids[i][j];
      if (i === 0) m.wall(x0, y0, x0, y1, s, side);
      if (j === 0) m.wall(x1, y0, x0, y0, s, side);
      if (i === cells - 1) m.wall(x1, y1, x1, y0, s, side);
      else m.opening(x1, y1, x1, y0, s, ids[i + 1][j], side, side, line);
      if (j === cells - 1) m.wall(x0, y1, x1, y1, s, side);
      else m.opening(x0, y1, x1, y1, s, ids[i][j + 1], side, side, line);
    }
  }
  for (let k = 0; k < floors; k++) {
    const x = k * 128;
    m.room(x, -256, x + 64, -192, { ...ROOM, heightfloor: 24 + k * 32, heightceiling: 32 + k * 32, lightlevel: k % 2 ? 255 : 128 },
      (edge) => ({ side: { texturemiddle: "BROWN1" }, line: edge === "north" ? { special: SPECIAL.Sector_Set3DFloor, arg0: tag, arg1: 1, arg3: 255 } : {} }));
  }
  m.room(VIEW_X, 0, VIEW_X + 768, 768, ROOM, () => ({ side: { texturemiddle: "STARTAN2" } }));
  m.thing({ x: VIEW_X + 384, y: 96, angle: 90, type: 1 });
  return m;
}

export function buildBigMeshWad() {
  return wad(mapLumps("MAP01", buildBigMeshMap()));
}

export const VANTAGES = [{ name: "end", at: { x: VIEW_X + 384, y: 96, z: 0, angle: 90, pitch: 0 } }];
export const BOXES = { MAP01: {
  ceiling: { box: [0.1, 0.02, 0.9, 0.3], ceiling: 6 },
  wall: { box: [0.35, 0.4, 0.65, 0.5], ceiling: 6 },
  floor: { box: [0.1, 0.62, 0.9, 0.8], ceiling: 6 },
} };

runScenarioIfMain(import.meta.url, () => ({ name: "bigmesh", wad: buildBigMeshWad(), maps: ["MAP01"], vantages: VANTAGES, boxes: BOXES }));
