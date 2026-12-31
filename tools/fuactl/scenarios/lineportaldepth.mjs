// [Doruk-Aksoy] A hall whose north wall shows its own south end, UZDoom against ours with r_portal_recursions at 2: exit 0 when the hall repeats twice and the third window is black in both.
//
// usage:  node scenarios/lineportaldepth.mjs [port]
import { UdmfMap, wad, mapLumps } from "../src/udmf.mjs";
import { runScenarioIfMain } from "../src/template.mjs";
import { THING, SPECIAL } from "../src/doomnums.mjs";

export const PORTAL_ID = 1;
export const DEST_ID = 2;
export const DEPTH = 2;
export const HALL = { width: 512, length: 512, height: 256 };
export const EYE = { x: 128, y: 128, height: 41 };
const HALL_SECTOR = { heightfloor: 0, heightceiling: HALL.height, texturefloor: "FLOOR4_8", textureceiling: "CEIL3_5", lightlevel: 224 };

export function buildLinePortalDepthMap() {
  const m = new UdmfMap();
  m.room(0, 0, HALL.width, HALL.length, HALL_SECTOR, (e) => ({
    side: { texturemiddle: { north: "STARTAN2", south: "STARG3", west: "BRICK1", east: "COMPBLUE" }[e] },
    line: { north: { special: SPECIAL.Line_SetPortal, id: PORTAL_ID, arg0: DEST_ID, arg1: PORTAL_ID, arg2: 0, arg3: 0 }, south: { id: DEST_ID } }[e] }));
  m.thing({ x: 420, y: 320, angle: 0, type: THING.TechPillar });
  m.thing({ x: EYE.x, y: EYE.y, angle: 90, type: 1 });
  return m;
}

export function buildLinePortalDepthWad() {
  return wad(mapLumps("MAP01", buildLinePortalDepthMap()));
}

// [Doruk-Aksoy] The distance from the eye to the window past the last hall drawn, straight ahead.
export const CLEARED_AT = HALL.length - EYE.y + DEPTH * HALL.length;

export const VANTAGES = [{ name: "hall", at: { x: EYE.x, y: EYE.y, z: 0, angle: 90, pitch: 0 } }];
// [Doruk-Aksoy] Right of the player's own back, which stands in the middle of every repeat: the third window, then the halls around it.
export const BOXES = { MAP01: {
  cleared: { box: [0.53, 0.39, 0.62, 0.51], ceiling: 3 },
  halls: { box: [0.65, 0.2, 0.9, 0.6], ceiling: 3 },
} };
const LIMIT = { r_portal_recursions: DEPTH };
export const SIDES = [{ name: "uz", uzdoom: true, cvars: LIMIT }, { name: "vk", cvars: LIMIT }];

runScenarioIfMain(import.meta.url, () => ({ name: "lineportaldepth", wad: buildLinePortalDepthWad(), maps: ["MAP01"], vantages: VANTAGES, boxes: BOXES, sides: SIDES }));
