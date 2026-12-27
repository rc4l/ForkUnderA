// [Doruk-Aksoy] skyboxturn's yard with the skybox's picture drawn at half the frame's size (fua_dg_skyportal_scale 2) against full: exit 0 when the sky fills the view the same way at both, rather than showing part of the picture twice as large.
//
// usage:  node scenarios/skyscale.mjs [port]
import { runScenarioIfMain } from "../src/template.mjs";
import { buildSkyboxTurnWad, VANTAGES } from "./skyboxturn.mjs";

// [Doruk-Aksoy] The sky over the wall, a little softer at half size.
export const BOXES = { MAP01: { west: { box: [0.1, 0.05, 0.9, 0.35], ceiling: 4 } } };

runScenarioIfMain(import.meta.url, () => ({ name: "skyscale", wad: buildSkyboxTurnWad(), maps: ["MAP01"], vantages: VANTAGES, boxes: BOXES,
  sides: [{ name: "full", cvars: { fua_dg_skyportal_scale: 1 } }, { name: "half", cvars: { fua_dg_skyportal_scale: 2 } }] }));
