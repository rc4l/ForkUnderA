// [Doruk-Aksoy] A sky yard whose west half shows one skybox and east half another, both in view at once, UZDoom against ours: exit 0 when Vulkan paints each half's sky from its own skybox, as UZDoom does, rather than both from the one with the most sky.
// [Doruk-Aksoy] MAP02 is four strips with four skyboxes in view, for fua_dg_skyportal_views' default and its frame time.
//
// usage:  node scenarios/skyboxmany.mjs [port]
import { UdmfMap, wad, mapLumps, pk3 } from "../src/udmf.mjs";
import { runScenarioIfMain } from "../src/template.mjs";
import { THING } from "../src/doomnums.mjs";

export const WEST_TID = 1, EAST_TID = 2;
const YARD = { heightfloor: 0, heightceiling: 256, texturefloor: "FLOOR4_8", textureceiling: "F_SKY1", lightlevel: 192 };
// [Doruk-Aksoy] The two skybox rooms look nothing alike, so one painted from the other's picture is far off.
export const ROOMS = {
  [WEST_TID]: { x: 4000, sector: { heightfloor: 0, heightceiling: 384, texturefloor: "FLOOR0_1", textureceiling: "CEIL5_1", lightlevel: 255 }, wall: "BRICK1" },
  [EAST_TID]: { x: 6000, sector: { heightfloor: 0, heightceiling: 384, texturefloor: "FLAT14", textureceiling: "FLAT14", lightlevel: 224 }, wall: "SP_HOT1" },
};

export function buildSkyboxManyMap() {
  const m = new UdmfMap();
  // [Doruk-Aksoy] Two halves side by side, each wall facing the half on its right, the seam between them two-sided.
  const yard = m.sector(YARD), east = m.sector(YARD);
  const side = { texturemiddle: "STARTAN2" };
  m.wall(0, 0, 0, 1024, yard, side);
  m.wall(0, 1024, 512, 1024, yard, side);
  m.wall(512, 0, 0, 0, yard, side);
  m.opening(512, 1024, 512, 0, yard, east);
  m.wall(512, 1024, 1024, 1024, east, side);
  m.wall(1024, 1024, 1024, 0, east, side);
  m.wall(1024, 0, 512, 0, east, side);
  m.thing({ x: 256, y: 512, angle: 0, type: THING.SkyPicker, arg0: WEST_TID });
  m.thing({ x: 768, y: 512, angle: 0, type: THING.SkyPicker, arg0: EAST_TID });
  for (const [tid, r] of Object.entries(ROOMS)) {
    m.room(r.x, 0, r.x + 512, 512, r.sector, () => ({ side: { texturemiddle: r.wall } }));
    m.thing({ x: r.x + 256, y: 256, height: 128, angle: 0, type: THING.SkyViewpoint, id: Number(tid) });
  }
  m.thing({ x: 512, y: 96, angle: 90, type: 1 });
  return { map: m, yard, east };
}

// [Doruk-Aksoy] MAP02's four skyboxes, a strip of the yard each, again nothing alike.
export const STRIP_ROOMS = [
  { tid: 11, x: 4000, sector: ROOMS[WEST_TID].sector, wall: "BRICK1" },
  { tid: 12, x: 5000, sector: ROOMS[EAST_TID].sector, wall: "SP_HOT1" },
  { tid: 13, x: 6000, sector: { heightfloor: 0, heightceiling: 384, texturefloor: "GRASS1", textureceiling: "GRASS1", lightlevel: 200 }, wall: "WOOD1" },
  { tid: 14, x: 7000, sector: { heightfloor: 0, heightceiling: 384, texturefloor: "CEIL3_5", textureceiling: "FLOOR4_8", lightlevel: 255 }, wall: "COMPBLUE" },
];
export const STRIP_WIDTH = 256;
const STRIP_YARD = { ...YARD, heightceiling: 512 };

export function buildSkyboxFourMap() {
  const m = new UdmfMap();
  const side = { texturemiddle: "STARTAN2" };
  // [Doruk-Aksoy] Four strips west to east, 1024 deep, each wall facing into its strip and each seam two-sided.
  const strips = STRIP_ROOMS.map(() => m.sector(STRIP_YARD));
  const W = STRIP_WIDTH, D = 1024;
  m.wall(0, 0, 0, D, strips[0], side);
  strips.forEach((sec, k) => {
    const x0 = k * W, x1 = x0 + W;
    m.wall(x0, D, x1, D, sec, side);
    m.wall(x1, 0, x0, 0, sec, side);
    if (k < strips.length - 1) m.opening(x1, D, x1, 0, sec, strips[k + 1]);
    else m.wall(x1, D, x1, 0, sec, side);
    m.thing({ x: x0 + W / 2, y: D / 2, angle: 0, type: THING.SkyPicker, arg0: STRIP_ROOMS[k].tid });
  });
  for (const r of STRIP_ROOMS) {
    m.room(r.x, 0, r.x + 512, 512, r.sector, () => ({ side: { texturemiddle: r.wall } }));
    m.thing({ x: r.x + 256, y: 256, height: 128, angle: 0, type: THING.SkyViewpoint, id: r.tid });
  }
  m.thing({ x: 2 * W, y: 32, angle: 90, type: 1 });
  return { map: m, strips };
}

export function buildSkyboxManyWad() {
  return pk3([
    { name: "maps/MAP01.wad", data: wad(mapLumps("MAP01", buildSkyboxManyMap().map)) },
    { name: "maps/MAP02.wad", data: wad(mapLumps("MAP02", buildSkyboxFourMap().map)) },
  ]);
}

// [Doruk-Aksoy] On the seam facing north and up, so the west half's sky fills the screen's left and the east half's its right.
// [Doruk-Aksoy] On MAP02, at the south wall's middle facing north and steeply up, the four strips' skies across the top of the screen.
export const VANTAGES = [{ name: "both", at: { x: 512, y: 96, z: 0, angle: 90, pitch: -35 } }, { name: "four", at: { x: 512, y: 32, z: 0, angle: 90, pitch: -45 } }];

// [Doruk-Aksoy] Each half's sky, clear of the seam.
export const BOXES = { MAP01: {
  west: { box: [0.05, 0.05, 0.4, 0.35], ceiling: 3, vantage: "both" },
  east: { box: [0.6, 0.05, 0.95, 0.35], ceiling: 3, vantage: "both" },
}, MAP02: {
  strip1: { box: [0.15, 0.05, 0.22, 0.3], ceiling: 3, vantage: "four" },
  strip2: { box: [0.33, 0.05, 0.47, 0.3], ceiling: 3, vantage: "four" },
  strip3: { box: [0.53, 0.05, 0.67, 0.3], ceiling: 3, vantage: "four" },
  strip4: { box: [0.78, 0.05, 0.85, 0.3], ceiling: 3, vantage: "four" },
} };

export const SIDES = [{ name: "uz", uzdoom: true }, { name: "vk" }];

runScenarioIfMain(import.meta.url, () => ({ name: "skyboxmany", wad: buildSkyboxManyWad(), maps: ["MAP01", "MAP02"],
  vantages: VANTAGES, boxes: BOXES, sides: SIDES }));
