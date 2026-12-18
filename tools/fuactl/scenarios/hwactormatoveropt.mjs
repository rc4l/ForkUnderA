// [Doruk-Aksoy] hwactormatover.mjs's checks launched with the SPIR-V optimizer on (fua_dg_spirv_optimize 1): exit 0 when a material over a texture shader still draws both once the optimizer strips what each program never reads.
//
// usage:  node scenarios/hwactormatoveropt.mjs [port]
import { runScenarioIfMain, compareSequence } from "../src/template.mjs";
import { buildHwActorMatOverPk3, VANTAGES, STEPS, BOXES } from "./hwactormatover.mjs";

runScenarioIfMain(import.meta.url, () => ({ name: "hwactormatoveropt", wad: buildHwActorMatOverPk3(), maps: ["MAP01"],
  vantages: VANTAGES, steps: STEPS, boxes: BOXES, sides: [{ name: "vk", launchCvars: { fua_dg_spirv_optimize: 1 } }] }), compareSequence);
