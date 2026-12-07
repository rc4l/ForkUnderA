// [rc4l] The fullscreen HUD and the weapon, UZDoom against ours: exit 0 when ours draws the weapon as UZDoom's 2D does, and draws the health and ammo corners at all.
//
// usage:  node scenarios/hud.mjs [port]
import { UdmfMap, wad, mapLumps } from "../src/udmf.mjs";
import { runScenarioIfMain, UZDOOM_VS_OURS } from "../src/template.mjs";

// [rc4l] A plain lit room; the HUD is what is being compared, the room is only what it is drawn over.
export function buildHudWad() {
  const m = new UdmfMap();
  m.room(0, 0, 512, 512, { heightfloor: 0, heightceiling: 160, texturefloor: "FLOOR4_8", textureceiling: "CEIL3_5", lightlevel: 192 },
    () => ({ side: { texturemiddle: "STARTAN2" } }));
  m.thing({ x: 256, y: 64, angle: 90, type: 1 });
  return wad(mapLumps("MAP01", m));
}

export const VANTAGES = [{ name: "room", at: { x: 256, y: 64, z: 0, angle: 90, pitch: 0 } }];

// [rc4l] The fullscreen HUD (screenblocks 11) with the weapon drawn.
// [Doruk-Aksoy] The corners are Zandronum's fullscreen HUD, laid out unlike UZDoom's, so they are judged against our view without the HUD.
const HUD = ["r_drawplayersprites 1", "screenblocks 11"];
export const SIDES = [...UZDOOM_VS_OURS.map((s) => ({ ...s, commands: HUD })), { name: "vkNoHud", commands: ["r_drawplayersprites 1", "screenblocks 12"] }];

// [rc4l] At 1280x720, clear of the console lines and the paused Vulkan frame's PAUSE: the health icon and count, the ammo count and icon (9.3 and 3.9 against no HUD), and the weapon, which a HUD quad that took stack garbage for a fixed colormap drew solid black.
export const BOXES = {
  MAP01: {
    health: { box: [0.0, 0.95, 0.1, 1.0], pair: ["vk", "vkNoHud"], floor: 5 },
    ammo: { box: [0.86, 0.96, 0.99, 0.995], pair: ["vk", "vkNoHud"], floor: 2 },
    weapon: { box: [0.4, 0.78, 0.6, 1.0], pair: ["uz", "vk"], ceiling: 3 },
  },
};

runScenarioIfMain(import.meta.url, () => ({ name: "hud", wad: buildHudWad(), maps: ["MAP01"],
  vantages: VANTAGES, boxes: BOXES, sides: SIDES }));
