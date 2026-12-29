// [Doruk-Aksoy] Craters that meet (features/level-edit, fua_DigSector) pictured as the blasts left them beside the same with everything made again whole each time: exit 0 when the two draw alike and neither draws like the hall without them.
//
// usage:  node scenarios/leveleditdigpictures.mjs [port]
import { runScenarioIfMain, MUTE } from "../src/template.mjs";
import { buildPk3 } from "./leveleditdig.mjs";

const vantage = (name, x, y, z, angle, pitch) => ({ name, at: { x, y, z, angle, pitch } });
export const VANTAGES = [vantage("merged", 280, 20, 60, 90, 45), vantage("pieces", 460, 320, 60, 180, 35), vantage("onlynew", 460, 512, 60, 180, 35), vantage("average", 460, 896, 60, 180, 35),
  vantage("atwall", 240, 1000, 40, 180, 25), vantage("room", 1200, 512, 40, 180, 20), vantage("intoroom", 840, 512, 40, 0, 20), vantage("ring", 500, 800, 80, 0, 30), vantage("rough", 700, 20, 90, 90, 45), vantage("spikes", 560, 1000, 90, 90, 45)];

const launchCvars = { ...MUTE };
const commands = ["puke 970"];
export const SIDES = [
  { name: "patched", launchCvars, commands },
  { name: "whole", launchCvars, cvars: { fua_leveledit_patch: 0 }, commands },
  { name: "mesh", launchCvars, cvars: { fua_leveledit_patchmesh: 0 }, commands },
  { name: "plain", launchCvars },
];

// [Doruk-Aksoy] Below the console's lines, which name each side's own file.
const box = [0, 0.06, 1, 1];
export const BOXES = { MAP01: { whole: { box, ceiling: 0.05 }, mesh: { box, ceiling: 0.02, pair: ["patched", "mesh"] }, changed: { box, floor: 0.5, pair: ["patched", "plain"] } } };

runScenarioIfMain(import.meta.url, () => ({ name: "leveleditdigpictures", wad: buildPk3(), maps: ["MAP01"], vantages: VANTAGES, boxes: BOXES, sides: SIDES, pinTics: true }));
