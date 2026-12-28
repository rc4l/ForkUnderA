// [Doruk-Aksoy] The smartchase lanes with walkers of no flag and the server's sv_fua_smartchase 0: MAP01 follows the maps by the gameinfo block's fua_smartchase = 2, and MAP02 keeps the plain chase by its own fua_smartchase = 0.
//
// usage:  node scenarios/smartchasemapinfo.mjs [port]
import { runScenarioIfMain, compareCounter } from "../src/template.mjs";
import { buildLanesWad, COUNT_AFTER_TICS, COUNTERS as LANES_COUNTERS, SIDES as LANES_SIDES, VANTAGES } from "./smartchase.mjs";

export const MAPS = ["MAP01", "MAP02"];
export const MAPINFO = `gameinfo
{
	fua_smartchase = 2
}
map MAP01 "The mod's choice" {}
map MAP02 "Its own choice"
{
	fua_smartchase = 0
}
`;
// [Doruk-Aksoy] The plain chase leaves 11 or 12 of the door lane's 12 at the wall beside their door, and the maps 3 at the most.
export const DOOR_LEAST = 6;
const door = LANES_COUNTERS.find((c) => c.label.startsWith("door "));
export const countersOf = (map) => (map === "MAP01" ? LANES_COUNTERS : [{ ...door, ceiling: undefined, floor: DOOR_LEAST }]);
export const SIDES = LANES_SIDES.map((side) => ({ ...side, name: "mapinfo", launchCvars: { ...side.launchCvars, sv_fua_smartchase: 0 } }));

runScenarioIfMain(import.meta.url, () => ({ name: "smartchasemapinfo", wad: buildLanesWad("", { maps: MAPS, mapinfo: MAPINFO }), maps: MAPS, vantages: VANTAGES,
  counter: countersOf, sides: SIDES, holdTics: COUNT_AFTER_TICS + 70 }), compareCounter);
