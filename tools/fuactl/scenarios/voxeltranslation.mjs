// [MGOOOOOO] A voxel drawn with a translation beside the same voxel without one, UZDoom against ours: exit 0 when ours draws the translated voxel in its translated colours, where it read each colour from the palette texel with its two hex digits swapped.
//
// usage:  node scenarios/voxeltranslation.mjs [port]
import { UdmfMap, wad, mapLumps } from "../src/udmf.mjs";
import { kvxBox } from "../src/kvx.mjs";
import { runScenarioIfMain } from "../src/template.mjs";

export const PLAIN = 20210;
export const TRANSLATED = 20211;

// [MGOOOOOO] Two columns drawn as the same red voxel box, the second with Doom's red ramp turned into its blue one.
const DECORATE = `actor ZXVoxelPlain : Column ${PLAIN}\n{\n}\n`
  + `actor ZXVoxelTranslated : Column ${TRANSLATED}\n{\n  Translation "176:191=192:207"\n}\n`;

// [MGOOOOOO] One bright room, the translated box left of the plain one ahead of the player.
function room() {
  const m = new UdmfMap();
  m.room(0, 0, 1024, 1024, { heightfloor: 0, heightceiling: 256, texturefloor: "FLOOR4_8", textureceiling: "CEIL3_5", lightlevel: 255 },
    () => ({ side: { texturemiddle: "STARTAN2" } }));
  m.thing({ x: 512, y: 300, angle: 90, type: 1 });
  m.thing({ x: 400, y: 700, angle: 90, type: TRANSLATED });
  m.thing({ x: 624, y: 700, angle: 90, type: PLAIN });
  return m;
}

// [MGOOOOOO] The column's sprite is the voxel, an 8-wide red box (its palette's entry 1, which a translated copy read from entry 16's texel) scaled to 48 units.
export function buildVoxelTranslationWad() {
  return wad([{ name: "DECORATE", data: DECORATE }, ...mapLumps("MAP01", room()),
    { name: "VOXELDEF", data: 'COLUA = "ZXCUBE" { scale = 6.0 }\n' },
    { name: "VX_START", data: "" }, { name: "ZXCUBE", data: kvxBox(8, 8, 8) }, { name: "VX_END", data: "" }]);
}

export const VANTAGES = [{ name: "facing", at: { x: 512, y: 460, z: 0, angle: 90, pitch: 0 } }];

// [MGOOOOOO] Inside each box's front face; main drew the translated one black where UZDoom draws it in Doom's palest blue, the plain one red in both.
export const BOXES = { MAP01: {
  translated: { box: [0.28, 0.50, 0.36, 0.63], ceiling: 3, block: 4 },
  plain: { box: [0.64, 0.50, 0.72, 0.63], ceiling: 3, block: 4 },
} };

runScenarioIfMain(import.meta.url, () => ({ name: "voxeltranslation", wad: buildVoxelTranslationWad(), maps: ["MAP01"],
  vantages: VANTAGES, boxes: BOXES }));
