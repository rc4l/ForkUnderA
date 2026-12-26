// [Doruk-Aksoy] A sky yard whose west half shows one skybox and east half another, both in view at once, UZDoom against ours: exit 0 when Vulkan paints each half's sky from its own skybox, as UZDoom does, rather than both from the one with the most sky.
//
// usage:  node scenarios/skyboxmany.mjs [port]
import { UdmfMap, wad, mapLumps } from "../src/udmf.mjs";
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

export function buildSkyboxManyWad() {
  return wad(mapLumps("MAP01", buildSkyboxManyMap().map));
}

// [Doruk-Aksoy] On the seam facing north and up, so the west half's sky fills the screen's left and the east half's its right.
export const VANTAGES = [{ name: "both", at: { x: 512, y: 96, z: 0, angle: 90, pitch: -35 } }];

// [Doruk-Aksoy] Each half's sky, clear of the seam.
export const BOXES = { MAP01: {
  west: { box: [0.05, 0.05, 0.4, 0.35], ceiling: 3 },
  east: { box: [0.6, 0.05, 0.95, 0.35], ceiling: 3 },
} };

export const SIDES = [{ name: "uz", uzdoom: true }, { name: "vk" }];

runScenarioIfMain(import.meta.url, () => ({ name: "skyboxmany", wad: buildSkyboxManyWad(), maps: ["MAP01"],
  vantages: VANTAGES, boxes: BOXES, sides: SIDES }));
