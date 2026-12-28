// [Doruk-Aksoy] The smartchase lanes with sv_fua_monsterstairs on as well: its lift after a failed step must not make walkers forget the door or the walker they ran into (features/monster-stairs).
//
// usage:  node scenarios/smartchasestairs.mjs [port]
import { runScenarioIfMain, compareCounter } from "../src/template.mjs";
import { buildLanesWad, COUNT_AFTER_TICS, COUNTERS as LANES_COUNTERS, SIDES as LANES_SIDES, VANTAGES } from "./smartchase.mjs";

// [Doruk-Aksoy] The cvar turns features/chase-trim off, which leaves up to 6 of the door lane's 12 in a rare run (54 runs), where a door no walker opens keeps all 12.
export const DOOR_CEILING = 8;
export const COUNTERS = LANES_COUNTERS.map((c) => (c.label.startsWith("door ") ? { ...c, ceiling: DOOR_CEILING } : c));
export const SIDES = LANES_SIDES.map((side) => ({ ...side, name: "stairs", launchCvars: { ...side.launchCvars, sv_fua_monsterstairs: 1 } }));

runScenarioIfMain(import.meta.url, () => ({ name: "smartchasestairs", wad: buildLanesWad(), maps: ["MAP01"], vantages: VANTAGES,
  counter: COUNTERS, sides: SIDES, holdTics: COUNT_AFTER_TICS + 70 }), compareCounter);
