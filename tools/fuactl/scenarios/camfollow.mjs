// [Doruk-Aksoy] UZDoom's +CAMFOLLOWSPLAYER: exit 0 when a camera texture whose camera follows the player shows what UZDoom's camera standing at the player's eye shows, where the unflagged camera shows its far room as UZDoom's does.
//
// UZDoom's own following camera draws the player's sprite across its view, which ours leaves out, so UZDoom's camera at the player's eye, the player hidden, is the reference.
//
// usage:  node scenarios/camfollow.mjs [port]
import { UdmfMap, wad, mapLumps } from "../src/udmf.mjs";
import { acs0, PCD } from "../src/acs.mjs";
import { runScenarioIfMain } from "../src/template.mjs";

const ANIMDEFS = "cameratexture FUACAM 256 128 fit 128 64\n";
const CAMERA_TID = 5, CAMERA_NUM = 15170;
// [Doruk-Aksoy] The player's start and eye height, where the `eye` camera stands.
const PLAYER = { x: 256, y: 128, angle: 90 }, EYE_HEIGHT = 41;

// [Doruk-Aksoy] The camera, an invisible actor turning its view round so a follow sees the wall behind the player, not the screen it is drawn on; `follow` follows the player, `eye` stands at the player's eye.
const cameraDecorate = (mode) => `actor ZxFollowCam ${CAMERA_NUM}\n{\n  +NOGRAVITY\n  +NOINTERACTION\n${mode === "follow" ? "  +CAMFOLLOWSPLAYER\n" : ""}${mode === "eye" ? "  CameraHeight 0\n" : ""}  States\n  {\n  Spawn:\n    TNT1 A 0 NoDelay A_SetViewAngle(180)\n    TNT1 A -1\n    Stop\n  }\n}\n`;

// [Doruk-Aksoy] cameratex's rooms: the player's, its north wall the screen and its south wall brick, and a bright red and blue one far off that the camera stands in unless at the player's eye.
export function buildCamFollowWad(mode = "follow") {
  const m = new UdmfMap();
  m.room(0, 0, 512, 512, { heightfloor: 0, heightceiling: 128, texturefloor: "FLOOR4_8", textureceiling: "CEIL3_5",
    lightlevel: 192 }, (edge) => ({ side: { texturemiddle: edge === "north" ? "FUACAM" : edge === "south" ? "BRICK1" : "STARTAN2" } }));
  m.thing({ ...PLAYER, type: 1 });
  m.room(1792, 0, 2304, 512, { heightfloor: 0, heightceiling: 256, texturefloor: "FLAT5_3", textureceiling: "CEIL3_5",
    lightlevel: 255 }, () => ({ side: { texturemiddle: "COMPBLUE" } }));
  const at = mode === "eye" ? { ...PLAYER, height: EYE_HEIGHT } : { x: 1856, y: 256, height: 120, angle: 0 };
  m.thing({ ...at, type: CAMERA_NUM, id: CAMERA_TID });
  const behavior = acs0([PCD.PUSHNUMBER, CAMERA_TID, PCD.PUSHNUMBER, 0, PCD.PUSHNUMBER, 90,
    PCD.SETCAMERATOTEXTURE, PCD.TERMINATE], ["FUACAM"]);
  const hide = mode === "eye" ? [{ name: "ZSCRIPT", data: HIDE_PLAYER_ZSCRIPT }, { name: "MAPINFO", data: HIDE_PLAYER_MAPINFO }] : [];
  return wad([{ name: "ANIMDEFS", data: ANIMDEFS }, { name: "DECORATE", data: cameraDecorate(mode) }, ...hide, ...mapLumps("MAP01", m, { behavior })]);
}

// [Doruk-Aksoy] UZDoom's camera at the eye would draw the player standing there across its view, which a follow never shows, so the reference hides them.
const HIDE_PLAYER_ZSCRIPT = `version "4.10"\nclass ZxHidePlayer : EventHandler\n{\n\toverride void WorldTick() { let mo = players[consoleplayer].mo; if (mo) mo.bInvisible = true; }\n}\n`;
const HIDE_PLAYER_MAPINFO = "GameInfo\n{\n\tAddEventHandlers = \"ZxHidePlayer\"\n}\n";

// [Doruk-Aksoy] Facing the screen, which then shows the player's room behind them.
export const VANTAGES = [{ name: "screen", at: { x: PLAYER.x, y: PLAYER.y, z: 0, angle: PLAYER.angle, pitch: 0 } }];

const SCREEN = [0.26, 0.33, 0.74, 0.57];
// [Doruk-Aksoy] The follow within 3 of UZDoom's camera at the eye, the far room within 3 of UZDoom's, and the follow at least 10 off the far room.
export const BOXES = { MAP01: {
  follow: { box: SCREEN, pair: ["uzeye", "vk"], ceiling: 3 },
  screen: { box: SCREEN, pair: ["uzplain", "vkplain"], ceiling: 3 },
  "screen-ours": { box: SCREEN, pair: ["vk", "vkplain"], floor: 10 },
} };

export const SIDES = [
  { name: "uzeye", uzdoom: true, wad: buildCamFollowWad("eye") },
  { name: "vk" },
  { name: "uzplain", uzdoom: true, wad: buildCamFollowWad("plain") },
  { name: "vkplain", wad: buildCamFollowWad("plain") },
];

runScenarioIfMain(import.meta.url, () => ({ name: "camfollow", wad: buildCamFollowWad(), maps: ["MAP01"],
  vantages: VANTAGES, boxes: BOXES, sides: SIDES, pinTics: true }));
