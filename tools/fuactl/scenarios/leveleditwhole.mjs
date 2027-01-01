// [Doruk-Aksoy] A real map changed all over by a script (features/level-edit), pictured as the changes left it beside the same map with everything made again whole each time: exit 0 when the two draw alike and neither draws like the map unchanged.
//
// usage:  node scenarios/leveleditwhole.mjs [port]
import { pk3 } from "../src/udmf.mjs";
import { runScenarioIfMain, MUTE } from "../src/template.mjs";
import { library } from "./leveledit.mjs";

const vantage = (name, x, y, angle) => ({ name, at: { x, y, angle, pitch: 5 } });
export const VANTAGES = [vantage("start", -192, -192, 0), vantage("north", 1088, 392, 90), vantage("east", 1504, 960, 180), vantage("middle", 448, -328, 35), vantage("south", 1664, -1008, 135)];

const launchCvars = { ...MUTE, sv_nomonsters: 1 };
const commands = ["puke 931"];
export const SIDES = [
  { name: "patched", launchCvars, commands },
  { name: "whole", launchCvars, cvars: { fua_leveledit_patch: 0 }, commands },
  { name: "mesh", launchCvars, cvars: { fua_leveledit_patchmesh: 0 }, commands },
  { name: "plain", launchCvars },
];

// [Doruk-Aksoy] Below the console's lines, which name each side's own file.
const box = [0, 0.06, 1, 1];
// [Doruk-Aksoy] The whole tree cuts walls elsewhere, so a pixel along a cut may differ; the mesh made again on the same tree may only round a colour.
export const BOXES = { MAP01: { whole: { box, ceiling: 0.05 }, mesh: { box, ceiling: 0.02, pair: ["patched", "mesh"] }, changed: { box, floor: 0.5, pair: ["patched", "plain"] } } };

runScenarioIfMain(import.meta.url, () => ({ name: "leveleditwhole", wad: pk3(library()), maps: ["MAP01"], vantages: VANTAGES, boxes: BOXES, sides: SIDES, pinTics: true }));
