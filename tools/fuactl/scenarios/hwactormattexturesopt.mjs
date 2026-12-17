// [Doruk-Aksoy] hwactormattextures.mjs's checks launched with the SPIR-V optimizer on (fua_dg_spirv_optimize 1): exit 0 when a fua_Material's Texture lines still reach its shader once the optimizer strips what each program never reads.
//
// usage:  node scenarios/hwactormattexturesopt.mjs [port]
import { runScenarioIfMain, compareSequence } from "../src/template.mjs";
import { buildHwActorMatTexturesPk3, VANTAGES, STEPS, BOXES } from "./hwactormattextures.mjs";

runScenarioIfMain(import.meta.url, () => ({ name: "hwactormattexturesopt", wad: buildHwActorMatTexturesPk3(), maps: ["MAP01"],
  vantages: VANTAGES, steps: STEPS, boxes: BOXES, sides: [{ name: "vk", launchCvars: { fua_dg_spirv_optimize: 1 } }] }), compareSequence);
