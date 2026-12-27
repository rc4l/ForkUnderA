// [Doruk-Aksoy] Sixteen closets, each with four wide monsters shoulder to shoulder along its front wall and no one at the doorway: with sv_fua_smartchase 2 those on the wall must make way for those beside the door, so most are out in 20 s, where the maps alone leave most of them stuck (features/smart-chase, crowd.cpp).
//
// usage:  node scenarios/smartchasecrowds.mjs [port]
import { runScenarioIfMain, compareCounter, MUTE } from "../src/template.mjs";
import { buildClosetsWad, countersFor, RUN_SCRIPT, WAKE_TICS } from "./chaseclosets.mjs";

export const COUNT_AFTER_TICS = 20 * 35;
export const MANCUBUS = 67, ARACHNOTRON = 68;
export const RADIUS = { [MANCUBUS]: 48, [ARACHNOTRON]: 64 };
export const SIZE = 520, DEPTH = 140;
export const FRONT = [[MANCUBUS, 50, -206], [ARACHNOTRON, 66, -66], [ARACHNOTRON, 66, 66], [MANCUBUS, 50, 206]];

// [Doruk-Aksoy] All under one TID, so each closet's counter holds those of all sixteen, since a single door is left to chance.
export const CLOSETS = Array.from({ length: 16 }, (_, i) => ({ name: `wedge${i + 1}`, tid: 101, size: SIZE, depth: DEPTH, at: FRONT, left: 38 }));
export const COUNTERS = countersFor(CLOSETS.slice(0, 1), COUNT_AFTER_TICS / 35);

export const VANTAGES = [{ name: "room", at: { x: 256, y: 5120, z: 0, angle: 0, pitch: 0 } }];
export const SIDES = [{ name: "wedges", launchCvars: { ...MUTE, sv_nomonsters: 0, sv_fua_smartchase: 2, i_timescale: 4 }, commands: ["notarget", `puke ${RUN_SCRIPT}`] }];

runScenarioIfMain(import.meta.url, () => ({ name: "smartchasecrowds", wad: buildClosetsWad(CLOSETS, COUNT_AFTER_TICS), maps: ["MAP01"], vantages: VANTAGES,
  counter: COUNTERS, sides: SIDES, holdTics: WAKE_TICS + COUNT_AFTER_TICS + 35 }), compareCounter);
