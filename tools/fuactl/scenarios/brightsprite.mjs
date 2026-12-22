// [Doruk-Aksoy] A sprite's brightmap judged against UZDoom texel for texel: exit 0 when a striped brightmap lights the same columns of a sprite in a pitch-dark room as UZDoom's does.
// [Doruk-Aksoy] The sprite is a TEXTURES canvas with an empty border, so it is trimmed (and, without mips, cropped) as mods' sprites are, and a brightmap a texel out of line moves every stripe.
//
// usage:  node scenarios/brightsprite.mjs [port]
import { UdmfMap, wad, mapLumps } from "../src/udmf.mjs";
import { runScenarioIfMain } from "../src/template.mjs";
import { encodePNG } from "../src/pngcore.mjs";

// [Doruk-Aksoy] The canvas, and where its opaque patch sits on it.
export const CANVAS = [48, 80];
export const PATCH = { x: 8, y: 8, w: 32, h: 64 };

// [Doruk-Aksoy] The patch: a colour ramp across it, so a stripe lit from the wrong column shows another colour too.
export function patchRGB() {
  const { w, h } = PATCH;
  const rgb = Buffer.alloc(w * h * 3);
  for (let y = 0; y < h; y++)
    for (let x = 0; x < w; x++) rgb.set([90 + 5 * x, 230 - 4 * x, 40 + 2 * y], (y * w + x) * 3);
  return rgb;
}

// [Doruk-Aksoy] The canvas-sized brightmap: white on every other pair of the patch's columns, black elsewhere.
export function brightmapRGB() {
  const [cw, ch] = CANVAS;
  const rgb = Buffer.alloc(cw * ch * 3);
  for (let y = PATCH.y; y < PATCH.y + PATCH.h; y++)
    for (let x = PATCH.x; x < PATCH.x + PATCH.w; x++)
      if ((x - PATCH.x) % 4 < 2) rgb.fill(255, (y * cw + x) * 3, (y * cw + x) * 3 + 3);
  return rgb;
}

// [Doruk-Aksoy] The sprite made the canvas, standing on its actor; the actor is not fullbright (Doom's lamps are, which would light it whole).
const TEXTURES = `Sprite "ZXBSA0", ${CANVAS[0]}, ${CANVAS[1]}
{
  Offset ${CANVAS[0] / 2}, ${PATCH.y + PATCH.h}
  Patch "ZXBSPIC", ${PATCH.x}, ${PATCH.y}
}
`;
const GLDEFS = "brightmap sprite ZXBSA0 { map ZXBSMAP }\n";
export const THING_TYPE = 15050;
const DECORATE = `actor ZXBrightStripes ${THING_TYPE}\n{\n  Radius 16\n  Height 64\n  States\n  {\n  Spawn:\n    ZXBS A -1\n    Stop\n  }\n}\n`;

// [Doruk-Aksoy] A room with no light at all, so only the brightmap shows the sprite.
export function buildBrightSpriteWad() {
  const m = new UdmfMap();
  m.room(0, 0, 512, 512, { heightfloor: 0, heightceiling: 128, texturefloor: "FLOOR4_8", textureceiling: "CEIL3_5", lightlevel: 0 },
    () => ({ side: { texturemiddle: "STARTAN2" } }));
  m.thing({ x: 256, y: 40, angle: 90, type: 1 });
  m.thing({ x: 256, y: 180, angle: 270, type: THING_TYPE });
  return wad([...brightSpriteLumps(), ...mapLumps("MAP01", m)]);
}

// [Doruk-Aksoy] The striped sprite's lumps without a map, for other scenarios' rooms too.
export function brightSpriteLumps() {
  return [
    { name: "TEXTURES", data: TEXTURES },
    { name: "GLDEFS", data: GLDEFS },
    { name: "DECORATE", data: DECORATE },
    { name: "P_START", data: "" },
    { name: "ZXBSPIC", data: encodePNG(PATCH.w, PATCH.h, patchRGB()) },
    { name: "P_END", data: "" },
    { name: "TX_START", data: "" },
    { name: "ZXBSMAP", data: encodePNG(CANVAS[0], CANVAS[1], brightmapRGB()) },
    { name: "TX_END", data: "" },
  ];
}

export const VANTAGES = [{ name: "lamp", at: { x: 256, y: 40, z: 0, angle: 90, pitch: 0 } }];

// [Doruk-Aksoy] The sprite's stripes on each of our binding paths; anything but rounding between the two engines fails.
const STRIPES = [0.4, 0.15, 0.6, 0.85];
export const BOXES = { MAP01: {
  stripes: { box: STRIPES, ceiling: 2, pair: ["uz", "bindless"] },
  stripesPerMaterial: { box: STRIPES, ceiling: 2, pair: ["uz", "per-material"] },
} };

// [Doruk-Aksoy] Ours bindless and with a binding per material, each against UZDoom, since each path binds the brightmap its own way.
export const SIDES = [{ name: "uz", uzdoom: true }, { name: "bindless", launchCvars: { fua_dg_bindless: "1" } }, { name: "per-material", launchCvars: { fua_dg_bindless: "0" } }];

runScenarioIfMain(import.meta.url, () => ({ name: "brightsprite", wad: buildBrightSpriteWad(), maps: ["MAP01"], vantages: VANTAGES, boxes: BOXES, sides: SIDES }));
