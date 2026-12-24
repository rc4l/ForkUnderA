// [Doruk-Aksoy] A court whose sky is a picked skybox, seen from a room under the level's default one through the court's horizon lines alone, UZDoom against ours: exit 0 when the court's sky is the picked skybox's as UZDoom's is.
//
// usage:  node scenarios/skyboxhorizon.mjs [port]
import { UdmfMap, wad, mapLumps } from "../src/udmf.mjs";
import { runScenarioIfMain } from "../src/template.mjs";
import { SPECIAL, THING } from "../src/doomnums.mjs";

// [Doruk-Aksoy] The picked skybox's tid, and where its room and the default's stand, far from the eye and from each other.
export const PICKED_TID = 2;
const DEFAULT_ROOM = [8000, 0];
const PICKED_ROOM = [8000, 4000];

// [Doruk-Aksoy] ZDCMP2's simulation room and watch tower window: every sky in view is a horizon line's, which features/horizon draws and which named no skybox, so the frame took the player's sector's.
export function buildSkyboxHorizonMap() {
  const m = new UdmfMap();
  const wall = { texturemiddle: "STARTAN2" };
  const room = m.sector({ heightfloor: 0, heightceiling: 128, texturefloor: "FLOOR4_8", textureceiling: "CEIL3_5", lightlevel: 192 });
  const court = m.sector({ heightfloor: 0, heightceiling: 512, texturefloor: "FLOOR4_8", textureceiling: "F_SKY1", lightlevel: 192 });
  m.wall(0, 0, 0, 512, room, wall);
  m.opening(0, 512, 1024, 512, room, court);
  m.wall(1024, 512, 1024, 0, room, wall);
  m.wall(1024, 0, 0, 0, room, wall);
  const horizon = { special: SPECIAL.Line_Horizon };
  m.wall(0, 512, 0, 2048, court, wall, horizon);
  m.wall(0, 2048, 1024, 2048, court, wall, horizon);
  m.wall(1024, 2048, 1024, 512, court, wall, horizon);
  m.skyboxRoom(DEFAULT_ROOM[0], DEFAULT_ROOM[1]);
  m.room(PICKED_ROOM[0], PICKED_ROOM[1], PICKED_ROOM[0] + 512, PICKED_ROOM[1] + 512, { heightfloor: 0, heightceiling: 384,
    texturefloor: "CEIL5_1", textureceiling: "FLOOR0_1", lightlevel: 255 }, () => ({ side: { texturemiddle: "COMPBLUE" } }));
  m.thing({ x: PICKED_ROOM[0] + 256, y: PICKED_ROOM[1] + 256, height: 128, angle: 0, type: THING.SkyViewpoint, id: PICKED_TID });
  m.thing({ x: 512, y: 1280, angle: 0, type: THING.SkyPicker, arg0: PICKED_TID });
  m.thing({ x: 512, y: 480, angle: 90, type: 1 });
  return m;
}

export const buildSkyboxHorizonWad = () => wad(mapLumps("MAP01", buildSkyboxHorizonMap()));

// [Doruk-Aksoy] From under the room's ceiling up at the court's sky, the only sky in view.
export const VANTAGES = [{ name: "court", at: { x: 512, y: 480, z: 0, angle: 90, pitch: -25 } }];

// [Doruk-Aksoy] The court's sky above its far horizon, which the default skybox's walls would paint brown and red.
export const BOXES = { MAP01: { sky: { box: [0.1, 0.02, 0.9, 0.25], ceiling: 16 } } };

runScenarioIfMain(import.meta.url, () => ({ name: "skyboxhorizon", wad: buildSkyboxHorizonWad(), maps: ["MAP01"],
  vantages: VANTAGES, boxes: BOXES }));
