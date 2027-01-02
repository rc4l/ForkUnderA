// [Doruk-Aksoy] The triangle crosshair, UZDoom and Vulkan: exit 0 when its outline is drawn and hollow, as Zandronum 3.3 draws it, its middle on the view's, and as UZDoom draws it once moved there.
//
// usage:  node scenarios/crosshair.mjs [port]
import { UdmfMap, wad, mapLumps } from "../src/udmf.mjs";
import { runScenarioIfMain, MUTE } from "../src/template.mjs";

// [Doruk-Aksoy] A plain dark room, so a filled-in crosshair reads plainly against the wall behind it.
export function buildCrosshairWad() {
  const m = new UdmfMap();
  m.room(0, 0, 512, 512, { heightfloor: 0, heightceiling: 160, texturefloor: "FLOOR4_8", textureceiling: "CEIL3_5", lightlevel: 96 },
    () => ({ side: { texturemiddle: "STARTAN2" } }));
  m.thing({ x: 256, y: 64, angle: 90, type: 1 });
  return wad(mapLumps("MAP01", m));
}

export const VANTAGES = [{ name: "room", at: { x: 256, y: 64, z: 0, angle: 90, pitch: 0 } }];

// [Doruk-Aksoy] XHAIRB6 (15x6, left offset 7) at exactly 4x, white, over the middle of a 1280x720 view with no status bar or weapon.
const VIEW = { ...MUTE, screenblocks: 12, r_drawplayersprites: 0, crosshairscale: 0, cl_fua_crosshair_scale: 4,
  crosshairhealth: 0, crosshaircolor: "ffffff", crosshairgrow: 0 };
export const SIDES = [
  // [Doruk-Aksoy] UZDoom at 4x too (its crosshairscale is the multiple up to 720 rows), white, health ignored, moved the 2 pixels left that its stored offset leaves the triangle off the middle.
  { name: "uz", uzdoom: { cvars: { crosshair: 6, crosshairscale: 4, crosshaircolors: 0, crosshaircolor: "ffffff", crosshairgrow: 0, crosshair_offset_x: -2 / 640 } } },
  { name: "vk", launchCvars: { ...VIEW, crosshair: 6 } },
  { name: "vknone", launchCvars: { ...VIEW, crosshair: 0 } },
];

// [Doruk-Aksoy] Pixel boxes of the 4x triangle drawn from (610, 360): inside its second and third rows, its base, the whole of it, and the end of its base that only a centred one reaches.
const px = (x0, y0, x1, y1) => [x0 / 1280, y0 / 720, x1 / 1280, y1 / 720];
const HOLLOW = px(631, 369, 649, 375);
const BASE = px(614, 381, 654, 383);
const WHOLE = px(610, 360, 670, 384);
const CENTRED = px(610, 380, 612, 384);

// [Doruk-Aksoy] Red-to-alpha read SmoothEdges' colour in the clear texels inside the outline, filling the triangle in on both renderers.
export const BOXES = { MAP01: {
  vkHollow: { box: HOLLOW, pair: ["vk", "vknone"], ceiling: 3, block: 2 },
  vkShown: { box: BASE, pair: ["vk", "vknone"], floor: 40, block: 2 },
  vkCentred: { box: CENTRED, pair: ["vk", "vknone"], floor: 40, block: 2 },
  uzVsVk: { box: WHOLE, pair: ["uz", "vk"], ceiling: 6, block: 4 },
} };

runScenarioIfMain(import.meta.url, () => ({ name: "crosshair", wad: buildCrosshairWad(), maps: ["MAP01"],
  vantages: VANTAGES, boxes: BOXES, sides: SIDES }));
