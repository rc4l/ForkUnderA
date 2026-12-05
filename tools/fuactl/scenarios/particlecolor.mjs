// [rc4l] particles' red fountain, UZDoom against ours from one engine frame: exit 0 when Vulkan's particles take the fountain's colour as UZDoom's do, rather than the particle texture's white.
//
// usage:  node scenarios/particlecolor.mjs [port]
import { runScenarioIfMain, UZDOOM_VS_OURS } from "../src/template.mjs";
import { buildParticlesWad } from "./particles.mjs";

// [rc4l] Close to the fountain, so its spray fills the middle of the frame.
export const VANTAGES = [{ name: "fountain", at: { x: 256, y: 300, z: 0, angle: 90, pitch: 0 } }];

// [Doruk-Aksoy] The spray's mean colour as one block, since the two engines' random numbers never place a particle alike.
export const BOXES = { MAP01: { spray: { box: [0.4, 0.2, 0.6, 0.7], block: 1024, ceiling: 1 } } };

// [Doruk-Aksoy] Square particles on both, UZDoom's default where ours is smooth.
export const SIDES = UZDOOM_VS_OURS.map((s) => ({ ...s, cvars: { r_particles_style: 0 } }));

runScenarioIfMain(import.meta.url, () => ({ name: "particlecolor", wad: buildParticlesWad(), maps: ["MAP01"],
  vantages: VANTAGES, boxes: BOXES, sides: SIDES, pinTics: true }));
