// [Doruk-Aksoy] UDMF color_sprites and coloradd_sprites on the weapon, UZDoom against ours: exit 0 when the pistol in each coloured bay matches UZDoom's.
//
// usage:  node scenarios/udmfweaponcolors.mjs [port]
import { UdmfMap, wad, mapLumps } from "../src/udmf.mjs";
import { runScenarioIfMain, uzdoomVsOurs } from "../src/template.mjs";

const BAY = 256, GAP = 64, DEPTH = 384, STAND = 64;
const ROOM = { heightfloor: 0, heightceiling: 128, texturefloor: "FLOOR4_8", textureceiling: "CEIL3_5", lightlevel: 192 };

// [Doruk-Aksoy] One closed bay per set of keys, the first plain so its match shows the frames agree before any colour does; the weapon takes its colour from the view's sector and its added colour from the player's, here the same.
export const BAYS = [
  {},
  { color_sprites: 0xff6000 },
  { coloradd_sprites: 0x000060 },
  { color_sprites: 0x60c0ff, coloradd_sprites: 0x400000 },
];

export const bayX = (i) => i * (BAY + GAP);

export function buildWeaponMap() {
  const m = new UdmfMap();
  BAYS.forEach((keys, i) => m.room(bayX(i), 0, bayX(i) + BAY, DEPTH, { ...ROOM, ...keys }, () => ({ side: { texturemiddle: "STARTAN2" } })));
  m.thing({ x: BAY / 2, y: STAND, angle: 90, type: 1 });
  return m;
}

export function buildUdmfWeaponColorsWad() {
  return wad(mapLumps("MAP01", buildWeaponMap()));
}

// [Doruk-Aksoy] Each bay faced north from near its south wall, level.
export const VANTAGES = BAYS.map((_, i) => ({ name: `bay${i}`, at: { x: bayX(i) + BAY / 2, y: STAND, z: 0, angle: 90, pitch: 0 } }));

// [Doruk-Aksoy] Boxes on the weapon in every bay, `box` where it is drawn.
export function weaponBoxes(box, ceiling) {
  return { MAP01: Object.fromEntries(BAYS.map((_, i) => [`weapon${i}`, { vantage: `bay${i}`, box, ceiling }])) };
}

// [Doruk-Aksoy] The pistol, low in the middle of the frame (fuzzweapon's box): both builds read 0.9 in the plain bay from its framing alone, a missing colour 9 and up.
export const BOXES = weaponBoxes([0.4, 0.78, 0.6, 1.0], 2);

// [Doruk-Aksoy] The harness hides the weapon everywhere, so each side shows it again.
export const SIDES = uzdoomVsOurs({ commands: ["r_drawplayersprites 1"] });

runScenarioIfMain(import.meta.url, () => ({ name: "udmfweaponcolors", wad: buildUdmfWeaponColorsWad(), maps: ["MAP01"],
  vantages: VANTAGES, boxes: BOXES, sides: SIDES }));
