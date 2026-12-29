// [Doruk-Aksoy] A sky floor in a mirror with Vulkan's reflections ray traced, UZDoom against ours: exit 0 when a ray leaving the level downward finds the top of the sky's texture again, as the dome's lower half shows it, rather than its last row.
//
// usage:  node scenarios/rtskybelow.mjs [port]
import { UdmfMap, wad, mapLumps } from "../src/udmf.mjs";
import { runScenarioIfMain } from "../src/template.mjs";
import { encodePNG } from "../src/pngcore.mjs";
import { SPECIAL } from "../src/doomnums.mjs";
import { SIDES } from "./rtsprites.mjs";

// [Doruk-Aksoy] Two flat bands, since a traced sky only comes near the dome's shape: blue over the texture's upper half and orange under it.
export const BANDS = { width: 256, height: 200, upper: [40, 80, 200], lower: [220, 120, 30] };

export function bandedSky() {
  const { width, height, upper, lower } = BANDS, px = Buffer.alloc(width * height * 3);
  for (let i = 0; i < width * height; i++) px.set(i < width * height / 2 ? upper : lower, i * 3);
  return encodePNG(width, height, px);
}

const MAPINFO = 'map MAP01 "Banded sky"\n{\n\tsky1 = "TBANDS", 0\n}\n';
const TEXTURES = `texture TBANDS, ${BANDS.width}, ${BANDS.height}\n{\n\tpatch BANDSKY, 0, 0\n}\n`;

// [Doruk-Aksoy] A room with sky for its floor and a mirror for its north wall.
export function buildRtSkyBelowMap() {
  const m = new UdmfMap();
  m.room(0, 0, 1024, 1024, { heightfloor: 0, heightceiling: 128, texturefloor: "F_SKY1", textureceiling: "CEIL3_5", lightlevel: 192 },
    (edge) => ({ side: { texturemiddle: "BRICK1" }, line: edge === "north" ? { special: SPECIAL.Line_Mirror } : {} }));
  m.thing({ x: 512, y: 512, angle: 90, type: 1 });
  return m;
}

export function buildRtSkyBelowWad() {
  return wad([{ name: "MAPINFO", data: MAPINFO }, { name: "TEXTURES", data: TEXTURES }, { name: "BANDSKY", data: bandedSky() }, ...mapLumps("MAP01", buildRtSkyBelowMap())]);
}

// [Doruk-Aksoy] Close to the glass, looking down into the reflected floor.
export const VANTAGES = [{ name: "down", at: { x: 512, y: 960, z: 0, angle: 90, pitch: 20 } }];

// [Doruk-Aksoy] Both sides of the player's own reflection.
export const BOXES = { MAP01: {
  left: { box: [0.05, 0.35, 0.3, 0.55], ceiling: 3 },
  right: { box: [0.7, 0.35, 0.95, 0.55], ceiling: 3 },
} };

runScenarioIfMain(import.meta.url, () => ({ name: "rtskybelow", wad: buildRtSkyBelowWad(), maps: ["MAP01"],
  vantages: VANTAGES, boxes: BOXES, sides: SIDES, needs: ["raytracing"], pinTics: true }));
