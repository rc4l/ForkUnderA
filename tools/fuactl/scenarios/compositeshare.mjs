// [Doruk-Aksoy] TEXTURES sprites, one pair identical and the rest each a single patch property apart, drawn with every composite its own picture against identical ones sharing: exit 0 when no pixel differs.
//
// usage:  node scenarios/compositeshare.mjs [port]
import { UdmfMap, wad, mapLumps } from "../src/udmf.mjs";
import { runScenarioIfMain } from "../src/template.mjs";

// [Doruk-Aksoy] A lamp with a half-translucent barrel over it; B repeats A under other offsets, and C to H each change one thing about the barrel.
const BARREL = { A: "Style Translucent\n    Alpha 0.5", B: "Style Translucent\n    Alpha 0.5", C: "Style Translucent\n    Alpha 0.5\n    FlipX",
  D: "Style Translucent\n    Alpha 0.5\n    Blend \"#FF0000\", 0.5", E: "Style Translucent\n    Alpha 0.5\n    Rotate 90", F: "Style Translucent\n    Alpha 0.5",
  G: "Style Translucent\n    Alpha 0.6", H: "Style Add\n    Alpha 0.5" };
export const FRAMES = Object.keys(BARREL);
const composite = (f) => `Sprite "ZXSH${f}0", 96, 96\n{\n  Offset ${f === "B" ? "40, 85" : "48, 90"}\n  Patch "COLUA0", 10, 30\n  Patch "BAR1A0", ${f === "F" ? 41 : 40}, 50\n  {\n    ${BARREL[f]}\n  }\n}\n`;
const actor = (f, i) => `actor ZXShare${f} ${15040 + i}\n{\n  Radius 16\n  Height 56\n  States\n  {\n  Spawn:\n    ZXSH ${f} -1\n    Stop\n  }\n}\n`;

// [Doruk-Aksoy] A lit room with the eight sprites in a row before the player.
export function buildCompositeShareWad() {
  const m = new UdmfMap();
  m.room(0, 0, 512, 512, { heightfloor: 0, heightceiling: 192, texturefloor: "FLOOR4_8", textureceiling: "CEIL3_5", lightlevel: 192 },
    () => ({ side: { texturemiddle: "STARTAN2" } }));
  m.thing({ x: 256, y: 48, angle: 90, type: 1 });
  FRAMES.forEach((f, i) => m.thing({ x: 102 + i * 44, y: 220, angle: 270, type: 15040 + i }));
  return wad([{ name: "TEXTURES", data: FRAMES.map(composite).join("") }, { name: "DECORATE", data: FRAMES.map(actor).join("") },
    ...mapLumps("MAP01", m)]);
}

export const SHARE_SIDES = [{ name: "unshared", launchCvars: { fua_share_composites: "0" } }, { name: "shared" }];
const VANTAGES = [{ name: "row", at: { x: 256, y: 48, z: 0, angle: 90, pitch: 0 } }];
// [Doruk-Aksoy] Every pixel below the console's notify lines, the weapon and status bar included, must match.
const BOXES = { MAP01: { frame: { box: [0, 0.07, 1, 1], block: 1, ceiling: 0 } } };

runScenarioIfMain(import.meta.url, () => ({ name: "compositeshare", wad: buildCompositeShareWad(), maps: ["MAP01"],
  vantages: VANTAGES, boxes: BOXES, sides: SHARE_SIDES }));
