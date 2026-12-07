// [rc4l] The first-person weapon of a player on a damaging floor, ours alone since UZDoom has no such tint: exit 0 when the tint changes it, judged in one paused frame with the tint on and then off.
//
// usage:  node scenarios/damagetintweapon.mjs [port]
import { runScenarioIfMain, compareSequence } from "../src/template.mjs";
import { buildDamageTintWad, VANTAGES, tintSteps } from "./damagetint.mjs";

// [rc4l] God mode off as damagetint turns it off, and the fullscreen HUD, which leaves the weapon's tinted bottom on screen.
export const COMMANDS = ["god", "r_drawplayersprites 1", "screenblocks 11"];

// [rc4l] The hand at the weapon's bottom edge, where the tint is full.
export const BOXES = { MAP01: { hand: { box: [0.45, 0.88, 0.56, 1.0], floor: 1 } } };

runScenarioIfMain(import.meta.url, () => ({ name: "damagetintweapon", wad: buildDamageTintWad(), maps: ["MAP01"],
  vantages: VANTAGES, boxes: BOXES, steps: tintSteps(COMMANDS) }), compareSequence);
