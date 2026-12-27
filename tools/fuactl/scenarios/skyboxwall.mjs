// [Doruk-Aksoy] A one-sided wall copying an EE skybox (Sector_SetPortal type 5), UZDoom against ours: exit 0 when the wall shows the skybox's room, as UZDoom's SkyLine draws it, rather than its own texture.
//
// usage:  node scenarios/skyboxwall.mjs [port]
import { UdmfMap, wad, mapLumps } from "../src/udmf.mjs";
import { runScenarioIfMain } from "../src/template.mjs";
import { THING, SPECIAL } from "../src/doomnums.mjs";

// [Doruk-Aksoy] The tag the SkyCamCompat's setup line names, which the wall's copy line names too.
export const TAG = 80;
const YARD = { heightfloor: 0, heightceiling: 256, texturefloor: "FLOOR4_8", textureceiling: "CEIL3_5", lightlevel: 192 };
const WALL = () => ({ side: { texturemiddle: "STARTAN2" } });
// [Doruk-Aksoy] The skybox's room looks nothing like the wall's own STARTAN2.
const SKY_ROOM = { heightfloor: 0, heightceiling: 384, texturefloor: "FLOOR0_1", textureceiling: "CEIL5_1", lightlevel: 255 };

export function buildSkyboxWallMap() {
  const m = new UdmfMap();
  m.room(0, 0, 1024, 1024, YARD, (e) => (e === "north"
    ? { ...WALL(), line: { special: SPECIAL.Sector_SetPortal, arg0: 0, arg1: 5, arg2: 0, arg3: TAG } } : WALL()));
  m.room(4000, 0, 4512, 512, SKY_ROOM, (e) => (e === "west"
    ? { side: { texturemiddle: "BRICK1" }, line: { special: SPECIAL.Sector_SetPortal, arg0: TAG, arg1: 2, arg2: 1 } } : { side: { texturemiddle: "BRICK1" } }));
  m.thing({ x: 4256, y: 256, height: 128, angle: 0, type: THING.SkyCamCompat });
  m.thing({ x: 512, y: 96, angle: 90, type: 1 });
  return m;
}

export function buildSkyboxWallWad() {
  return wad(mapLumps("MAP01", buildSkyboxWallMap()));
}

// [Doruk-Aksoy] At the south end facing the copied north wall.
export const VANTAGES = [{ name: "wall", at: { x: 512, y: 96, z: 0, angle: 90, pitch: 0 } }];
// [Doruk-Aksoy] The wall's middle, inside its edges and between floor and ceiling.
export const WALL_BOX = [0.3, 0.34, 0.7, 0.5];
export const BOXES = { MAP01: { wall: { box: WALL_BOX, ceiling: 3, vantage: "wall" } } };
export const SIDES = [{ name: "uz", uzdoom: true }, { name: "vk" }];

runScenarioIfMain(import.meta.url, () => ({ name: "skyboxwall", wad: buildSkyboxWallWad(), maps: ["MAP01"], vantages: VANTAGES, boxes: BOXES, sides: SIDES }));
