// [Doruk-Aksoy] A camera texture only the HUD shows, drawn by a HudMessage in its font, UZDoom against ours: exit 0 when the screen shows the camera's room, lit since the level began, not a white stand-in or the room's first dark picture (Ar Luminae's switch screens).
//
// usage:  node scenarios/camerahud.mjs [port]
import { UdmfMap, wad, mapLumps } from "../src/udmf.mjs";
import { acs0, hudMessage, setHudSize, PCD } from "../src/acs.mjs";
import { SPECIAL } from "../src/doomnums.mjs";
import { runScenarioIfMain } from "../src/template.mjs";

const ANIMDEFS = "cameratexture FUACAM 256 128 fit 256 128\n";
const CAMERA_TID = 5, CAMERA_ROOM = 7, LSPEC2DIRECT = 10;

export function buildCameraHudWad() {
  const m = new UdmfMap();
  // [Doruk-Aksoy] The player's room, where no wall or floor shows the camera.
  m.room(0, 0, 512, 512, { heightfloor: 0, heightceiling: 128, texturefloor: "FLOOR4_8", textureceiling: "CEIL3_5", lightlevel: 192 },
    () => ({ side: { texturemiddle: "STARTAN2" } }));
  m.thing({ x: 256, y: 128, angle: 90, type: 1 });
  m.room(1792, 0, 2304, 512, { heightfloor: 0, heightceiling: 256, texturefloor: "FLAT5_3", textureceiling: "CEIL3_5", lightlevel: 0, id: CAMERA_ROOM },
    () => ({ side: { texturemiddle: "COMPBLUE" } }));
  m.thing({ x: 1856, y: 256, height: 120, angle: 0, type: 9025, id: CAMERA_TID });
  // [Doruk-Aksoy] The room is lit after the camera's first picture, so one never drawn again stays dark.
  const behavior = acs0([PCD.PUSHNUMBER, CAMERA_TID, PCD.PUSHNUMBER, 0, PCD.PUSHNUMBER, 90, PCD.SETCAMERATOTEXTURE,
    ...setHudSize(640, 480), PCD.PUSHNUMBER, 0, PCD.SETFONT, ...hudMessage(1, { id: 3, hold: 0, x: 320, y: 100.1 }),
    PCD.DELAYDIRECT, 35, LSPEC2DIRECT, SPECIAL.Light_ChangeToValue, CAMERA_ROOM, 255, PCD.TERMINATE], ["FUACAM", "A"]);
  return wad([{ name: "ANIMDEFS", data: ANIMDEFS }, ...mapLumps("MAP01", m, { behavior })]);
}

export const VANTAGES = [{ name: "hud", at: { x: 256, y: 128, z: 0, angle: 90, pitch: 0 } }];

// [Doruk-Aksoy] Well inside the picture, which SetHudSize centres across the screen.
export const BOXES = { MAP01: { hud: { box: [0.36, 0.24, 0.64, 0.44], block: 8, ceiling: 3 } } };

runScenarioIfMain(import.meta.url, () => ({ name: "camerahud", wad: buildCameraHudWad(), maps: ["MAP01"],
  vantages: VANTAGES, boxes: BOXES }));
