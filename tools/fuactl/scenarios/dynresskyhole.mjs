// [Doruk-Aksoy] skyhole's bare wall under a skybox with the scene at half scale against full (features/dynres): exit 0 when the sky painted behind the world, where no sky surface covers it, is the same picture at both (ZDCMP2's sky wedges).
//
// usage:  node scenarios/dynresskyhole.mjs [port]
import { runScenarioIfMain, FULL_VS_HALF } from "../src/template.mjs";
import { buildSkyHoleWad, VANTAGES } from "./skyhole.mjs";

// [Doruk-Aksoy] The bare wall's span and the sky over it.
export const BOXES = { MAP01: { wall: { box: [0.1, 0.1, 0.9, 0.65], ceiling: 3 } } };

runScenarioIfMain(import.meta.url, () => ({ name: "dynresskyhole", wad: buildSkyHoleWad(), maps: ["MAP01"],
  vantages: VANTAGES, boxes: BOXES, sides: FULL_VS_HALF }));
