// [Doruk-Aksoy] UDMF's portal_ceil_disabled on a stacked ceiling (MAP01) and portal_ceil_norender on a skybox's (MAP02), UZDoom against ours: exit 0 when each still shows its portal, since UZDoom's PortalBlocksView heeds the flags on linked portals alone.
//
// usage:  node scenarios/portalflags.mjs [port]
import { UdmfMap, wad, mapLumps, pk3 } from "../src/udmf.mjs";
import { runScenarioIfMain } from "../src/template.mjs";
import { THING } from "../src/doomnums.mjs";

// [Doruk-Aksoy] stackportal's rooms with the lower ceiling's portal disabled, which a stack ignores.
export function buildDisabledStackMap() {
  const m = new UdmfMap();
  const { lower } = m.stackedRooms();
  m.sectors[lower].portal_ceil_disabled = true;
  m.thing({ x: 480, y: 256, angle: 0, type: 1 });
  return m;
}

export const SKYBOX_TID = 3;
// [Doruk-Aksoy] A sky yard picking a skybox whose room is nothing like the plain sky, its ceiling norender, which a skybox ignores.
export function buildNoRenderSkyMap() {
  const m = new UdmfMap();
  m.room(0, 0, 1024, 1024, { heightfloor: 0, heightceiling: 256, texturefloor: "FLOOR4_8", textureceiling: "F_SKY1", lightlevel: 192, portal_ceil_norender: true },
    () => ({ side: { texturemiddle: "STARTAN2" } }));
  m.thing({ x: 512, y: 512, angle: 0, type: THING.SkyPicker, arg0: SKYBOX_TID });
  m.room(4000, 0, 4512, 512, { heightfloor: 0, heightceiling: 384, texturefloor: "FLAT14", textureceiling: "FLAT14", lightlevel: 224 },
    () => ({ side: { texturemiddle: "SP_HOT1" } }));
  m.thing({ x: 4256, y: 256, height: 128, angle: 0, type: THING.SkyViewpoint, id: SKYBOX_TID });
  m.thing({ x: 512, y: 96, angle: 90, type: 1 });
  return m;
}

export function buildPortalFlagsWad() {
  return pk3([
    { name: "maps/MAP01.wad", data: wad(mapLumps("MAP01", buildDisabledStackMap())) },
    { name: "maps/MAP02.wad", data: wad(mapLumps("MAP02", buildNoRenderSkyMap())) },
  ]);
}

// [Doruk-Aksoy] Looking up and north, where the ceiling fills the top of the frame.
// [Doruk-Aksoy] One spot for both maps, since every map visits every vantage.
export const VANTAGES = [{ name: "up", at: { x: 256, y: 96, z: 0, angle: 90, pitch: -30 } }];
export const BOXES = {
  MAP01: { ceiling: { box: [0.0, 0.05, 1.0, 0.35], ceiling: 3, vantage: "up" } },
  MAP02: { sky: { box: [0.05, 0.05, 0.95, 0.3], ceiling: 3, vantage: "up" } },
};
export const SIDES = [{ name: "uz", uzdoom: true }, { name: "vk" }];

runScenarioIfMain(import.meta.url, () => ({ name: "portalflags", wad: buildPortalFlagsWad(), maps: ["MAP01", "MAP02"],
  vantages: VANTAGES, boxes: BOXES, sides: SIDES }));
