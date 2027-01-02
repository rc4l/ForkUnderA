// [Doruk-Aksoy] Sprites standing across the heights of see-through floors, UZDoom against ours: exit 0 when what of each lies behind a glass top shows through it and the rest over it, not the whole sprite over the glass (Ar Luminae's statue).
//
// usage:  node scenarios/planecuts.mjs [port]
import { wad, mapLumps } from "../src/udmf.mjs";
import { runScenarioIfMain } from "../src/template.mjs";
import { SPECIAL } from "../src/doomnums.mjs";
import { hall, pillars, ROOM } from "./wallorder.mjs";

// [Doruk-Aksoy] A glass block over sector tag, from one height to another, its control room off the map's side.
export function glass(m, tag, from, to, at, texture = "COMPBLUE") {
  m.room(2000 + at * 128, 2000, 2064 + at * 128, 2064, { ...ROOM, heightfloor: from, heightceiling: to, texturefloor: "FLAT14", textureceiling: "FLAT14" },
    (edge) => ({ side: { texturemiddle: texture }, ...(edge === "south" ? { line: { special: SPECIAL.Sector_Set3DFloor, arg0: tag, arg1: 3, arg2: 65, arg3: 170 } } : {}) }));
}

// [Doruk-Aksoy] A statue of glass columns of many heights, below the eye and above it, with sprites in it, behind it and beside it.
export function statue() {
  const { m, room } = hall();
  const tops = [[12, 30, 58], [24, 90, 36], [18, 50, 70]];
  tops.forEach((row, r) => row.forEach((top, c) => {
    const tag = 20 + r * 3 + c;
    m.block(440 + c * 48, 400 + r * 48, 488 + c * 48, 448 + r * 48, { ...ROOM, id: tag }, room);
    glass(m, tag, 0, top, r * 3 + c);
  }));
  pillars(m, [[512, 424], [470, 600], [560, 620], [700, 480], [360, 470]]);
  return m;
}

// [Doruk-Aksoy] A wide glass shelf over half the hall, its top under the eye, with sprites standing through it.
export function shelf() {
  const { m, room } = hall();
  m.block(256, 320, 768, 704, { ...ROOM, id: 20 }, room);
  glass(m, 20, 20, 28, 0);
  pillars(m, [[340, 400], [512, 500], [680, 640], [512, 800], [840, 500]]);
  return m;
}

// [Doruk-Aksoy] A narrow glass step with a corpse on the floor past it, seen through its top, which distance alone orders right and a plane put ahead of everything does not (Ar Luminae's glowing steps).
export function step() {
  const { m, room } = hall();
  m.block(480, 200, 544, 304, { ...ROOM, id: 20 }, room);
  glass(m, 20, 0, 24, 0);
  m.thing({ x: 512, y: 332, angle: 270, type: 18 });
  return m;
}

export const MAPS = ["MAP01", "MAP02", "MAP03"];

export function buildPlaneCutsWad() {
  return wad([...mapLumps("MAP01", statue()), ...mapLumps("MAP02", shelf()), ...mapLumps("MAP03", step())]);
}

export const VANTAGES = [
  { name: "front", at: { x: 512, y: 160, z: 0, angle: 90, pitch: 0 } },
  { name: "left", at: { x: 260, y: 200, z: 0, angle: 55, pitch: 0 } },
];

// [Doruk-Aksoy] The whole view, and the sprites behind the glass up close, which drawn whole over it are far off UZDoom's.
export const BOXES = {
  MAP01: { view: { box: [0.02, 0.05, 0.98, 0.95], ceiling: 1 }, within: { box: [0.47, 0.5, 0.53, 0.6], block: 8, ceiling: 2, vantage: "front" } },
  MAP02: { view: { box: [0.02, 0.05, 0.98, 0.95], ceiling: 1 }, through: { box: [0.48, 0.52, 0.52, 0.6], block: 8, ceiling: 2, vantage: "front" } },
  MAP03: { view: { box: [0.02, 0.05, 0.98, 0.95], ceiling: 1 }, past: { box: [0.45, 0.63, 0.55, 0.7], block: 8, ceiling: 2, vantage: "front" } },
};

runScenarioIfMain(import.meta.url, () => ({ name: "planecuts", wad: buildPlaneCutsWad(), maps: MAPS, vantages: VANTAGES, boxes: BOXES }));
