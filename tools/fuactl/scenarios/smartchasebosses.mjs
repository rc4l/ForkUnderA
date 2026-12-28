// [Doruk-Aksoy] The smartchase lanes for monsters as big as a Cyberdemon and a Spider Mastermind: MAP01 holds each lane's bosses left behind walls under a ceiling, and MAP02 shuts them in by lines that block monsters, one pen staying shut and the others opening after ten seconds, whose bosses must then come though no map of their size was read until then (features/smart-chase).
//
// usage:  node scenarios/smartchasebosses.mjs [port]
import { SPECIAL } from "../src/doomnums.mjs";
import { runScenarioIfMain, compareCounter } from "../src/template.mjs";
import { wad } from "../src/udmf.mjs";
import { COUNT_AFTER_TICS, laneCounter, lanesDefinitions, lanesMapLumps, SIDES as LANES_SIDES, ROOM } from "./smartchase.mjs";

export const MAPS = ["MAP01", "MAP02"];
export const PER_KIND = 2, CYBER = 40, SPIDER = 128;
export const BOSSES = { [CYBER]: { radius: 40, height: 110, speed: 16, tics: 3 }, [SPIDER]: { radius: 128, height: 100, speed: 12, tics: 3 } };
const WIDTH = 1600, HALF = WIDTH / 2, START = 1500;
export const LANES = [
  { name: "bosscup", kinds: [CYBER, SPIDER], walls: [[1000, -420, 1000, 420], [1000, 420, 2300, 420], [1000, -420, 2300, -420]], left: 0 },
  // [Doruk-Aksoy] Barely wide enough for each: 96 for the one 80 wide, 272 for the one 256 wide.
  { name: "gap96", kinds: [CYBER], walls: [[1000, -HALF, 1000, 500], [1000, 596, 1000, HALF]], left: 0 },
  { name: "gap272", kinds: [CYBER, SPIDER], walls: [[1000, -HALF, 1000, 400], [1000, 672, 1000, HALF]], left: 0 },
  { name: "bosszigzag", kinds: [CYBER, SPIDER], walls: [[300, -HALF, 300, 400], [800, -400, 800, HALF]], left: 0 },
];

// [Doruk-Aksoy] Each pen stands at the bottom of a cup 1800 deep, so a boss let out must walk away from the player for long, which the plain chase does not.
export const PEN_LINES = 77, OPEN_AFTER = 10 * 35, MONSTERS = 2;
const PENNED = 900;
const pen = (half, id) => {
  const x = PENNED, line = { blockmonsters: true, ...(id ? { id } : {}) };
  return [[x - half, -half, x + half, -half, line], [x + half, -half, x + half, half, line], [x + half, half, x - half, half, line], [x - half, half, x - half, -half, line]];
};
const cup = [[600, -350, 600, 350], [600, 350, 2400, 350], [600, -350, 2400, -350]];
export const PENS = [
  { name: "penshut", kinds: [CYBER], walls: [...cup, ...pen(160)], left: PER_KIND, stay: PER_KIND },
  { name: "penopens", kinds: [CYBER], walls: [...cup, ...pen(160, PEN_LINES)], left: 0 },
  { name: "widepenopens", kinds: [SPIDER], walls: [...cup, ...pen(270, PEN_LINES)], left: 0 },
];

const spec = { walkers: BOSSES, perKind: PER_KIND, space: WIDTH + 64, length: 2700, width: WIDTH, ceiling: 192 };
export const SPECS = {
  MAP01: { ...spec, lanes: LANES, place: (lane, kind, c, i) => [START + c * 250, (i - 0.5) * (kind === SPIDER ? 270 : 120)] },
  MAP02: { ...spec, lanes: PENS, later: [[OPEN_AFTER, SPECIAL.Line_SetBlocking, [PEN_LINES, 0, MONSTERS]]], place: (lane, kind, c, i) => [PENNED, (i - 0.5) * (kind === SPIDER ? 270 : 120)] },
};
export const buildBossesWad = (flag = "+FUA_SMARTCHASE") => wad([...MAPS.flatMap((map) => lanesMapLumps(map, SPECS[map])), ...lanesDefinitions(flag, { lanes: [...LANES, ...PENS], walkers: BOSSES })]);
export const countersOf = (map) => SPECS[map].lanes.map(laneCounter);
export const VANTAGES = [{ name: "room", at: { x: ROOM / 4, y: 1024, z: 0, angle: 0, pitch: 0 } }];

runScenarioIfMain(import.meta.url, () => ({ name: "smartchasebosses", wad: buildBossesWad(), maps: MAPS, vantages: VANTAGES,
  counter: countersOf, sides: LANES_SIDES, holdTics: COUNT_AFTER_TICS + 70 }), compareCounter);
