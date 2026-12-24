// [Doruk-Aksoy] A camera texture watching actors on glowing flats from the level's first frame: exit 0 when only the main thread reads a flat's glow, as two sprite lanes reading one crashed ZDCMP2.
// [Doruk-Aksoy] Covered: the camera's pass, which runs before the player's view and its tic derive, derives the actors on lanes; each block is one lane chunk on a flat of its own, lit 255 white so no wall bake reads the glow first.
//
// usage:  node scenarios/glowlanes.mjs [port]
import { UdmfMap, wad, mapLumps } from "../src/udmf.mjs";
import { runScenarioIfMain, compareCounter } from "../src/template.mjs";
import { THING } from "../src/doomnums.mjs";
import { acs0, PCD } from "../src/acs.mjs";

const CAMERA_TID = 5;
const CANDLE = 34;
// [Doruk-Aksoy] Flats that glow by GLDEFS with no colour of their own, so the first read averages the picture.
export const GLOW_FLATS = ["FLAT1", "FLAT2", "FLAT3", "FLAT5", "FLAT14", "FLOOR0_1", "FLOOR0_3", "FLOOR1_1"];
// [Doruk-Aksoy] One sprite chunk (kSpriteChunk) of actors per block.
export const PER_BLOCK = 32;
const ROOM = { heightceiling: 256, texturefloor: "FLOOR4_8", textureceiling: "CEIL3_5", lightlevel: 255 };
const FAR_X = 8192;

// [Doruk-Aksoy] The player's room, its east wall the camera's screen, and far off the camera before a row of glowing blocks full of candles.
export function buildGlowLanesWad() {
  const m = new UdmfMap();
  m.room(0, 0, 1024, 1024, { ...ROOM, heightfloor: 0 }, (edge) => ({ side: { texturemiddle: edge === "east" ? "GLOWCAM" : "STARTAN2" } }));
  m.thing({ x: 128, y: 512, angle: 0, type: 1 });
  const far = m.room(FAR_X, 0, FAR_X + 1024, 1024, { ...ROOM, heightfloor: 0 }, () => ({ side: { texturemiddle: "STARTAN2" } }));
  m.thing({ x: FAR_X + 64, y: 512, height: 64, angle: 0, type: THING.MapSpot, id: CAMERA_TID });
  GLOW_FLATS.forEach((flat, i) => {
    const x0 = FAR_X + 256 + i * 88;
    m.block(x0, 384, x0 + 80, 640, { ...ROOM, heightfloor: 0, texturefloor: flat }, far);
    for (let k = 0; k < PER_BLOCK; k++) m.thing({ x: x0 + 10 + (k % 4) * 20, y: 400 + Math.floor(k / 4) * 30, angle: 180, type: CANDLE });
  });
  const behavior = acs0([PCD.PUSHNUMBER, CAMERA_TID, PCD.PUSHNUMBER, 0, PCD.PUSHNUMBER, 90, PCD.SETCAMERATOTEXTURE, PCD.TERMINATE], ["GLOWCAM"]);
  return wad([{ name: "ANIMDEFS", data: "cameratexture GLOWCAM 256 128\n" },
    { name: "GLDEFS", data: `Glow\n{\n  Flats\n  {\n${GLOW_FLATS.map((f) => `    ${f}\n`).join("")}  }\n}\n` },
    ...mapLumps("MAP01", m, { behavior })]);
}

const GLOW_ROW = "texture/glow_color\\s+\\S+\\s+";
export const COUNTER = [
  { command: "fua_seams", label: "everyFlatGlowRead", pattern: `${GLOW_ROW}(\\d+) entries`, floor: GLOW_FLATS.length },
  { command: "fua_seams", label: "glowReadOnMainOnly", pattern: `${GLOW_ROW}\\d+ entries\\s+(\\d+) violations`, ceiling: 0 },
  // [Doruk-Aksoy] The total, the line that starts with its count, not the first seam's row.
  { command: "fua_seams", label: "noSeamViolations", pattern: "(?:^|\\n)(\\d+) violations", ceiling: 0 },
];

export const VANTAGES = [{ name: "screen", at: { x: 128, y: 512, z: 0, angle: 0, pitch: 0 } }];

runScenarioIfMain(import.meta.url, () => ({ name: "glowlanes", wad: buildGlowLanesWad(), maps: ["MAP01"], vantages: VANTAGES, counter: COUNTER,
  holdTics: 70 }), compareCounter);
