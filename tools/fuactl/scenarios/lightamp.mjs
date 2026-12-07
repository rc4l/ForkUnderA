// [rc4l] Light amplification's night-vision green, UZDoom against ours: exit 0 when Vulkan tints the world, the sky, a sprite and the weapon as UZDoom's main.fp does, at full light in a dark alcove too.
//
// usage:  node scenarios/lightamp.mjs [port]
import { runScenarioIfMain } from "../src/template.mjs";
import { buildFixedColormapWad, VANTAGES, BOXES, fixedColormapSides } from "./fixedcolormap.mjs";

// [Doruk-Aksoy] The green tint on both, which UZDoom leaves off by default (gl_enhanced_nightvision) and we turn on.
export const NIGHT_VISION_SIDES = fixedColormapSides("Infrared").map((s) => ({ ...s, cvars: { r_enhanced_nightvision: 1 } }));

runScenarioIfMain(import.meta.url, () => ({ name: "lightamp", wad: buildFixedColormapWad(), maps: ["MAP01"],
  vantages: VANTAGES, boxes: BOXES, sides: NIGHT_VISION_SIDES }));
