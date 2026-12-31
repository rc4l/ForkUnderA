// [Doruk-Aksoy] The smartchase lanes for flying monsters of a Cacodemon's and a Lost Soul's size, each lane closed by something the plain chase stalls at or no walker gets over: a cup, baffles, a window high in the wall and a ledge; a slit lower than they are must hold them all, and so must a line that blocks flyers (features/smart-chase).
//
// usage:  node scenarios/smartchaseflyers.mjs [port]
import { runScenarioIfMain, compareCounter } from "../src/template.mjs";
import { wad } from "../src/udmf.mjs";
import { COUNT_AFTER_TICS, laneCounter, lanesDefinitions, lanesMapLumps, SIDES, ROOM } from "./smartchase.mjs";

const CEILING = 320, WIDTH = 704, HALF = WIDTH / 2, PER_KIND = 4;
export const CACO = 31, SOUL = 16;
export const FLYERS = { [SOUL]: { speed: 8, tics: 4, flags: "+FLOAT +NOGRAVITY" }, [CACO]: { speed: 8, tics: 3, flags: "+FLOAT +NOGRAVITY" } };
// [Doruk-Aksoy] A wall across the lane at 700 with one opening 128 wide beside its middle, between a floor and a ceiling of its own.
const slot = (floor, ceiling, props = {}) => ({ kinds: [SOUL, CACO], walls: [[700, -HALF, 700, 140], [700, 268, 700, HALF]], parts: [{ box: [700, 140, 716, 268], sector: { heightfloor: floor, heightceiling: ceiling }, ...props }] });
export const LANES = [
  { name: "flycup", kinds: [SOUL, CACO], walls: [[700, -220, 700, 220], [700, 220, 1500, 220], [700, -220, 1500, -220]], left: 1 },
  { name: "flyzigzag", kinds: [SOUL, CACO], walls: [[200, -HALF, 200, 192], [400, -192, 400, HALF], [600, -HALF, 600, 192]], left: 1 },
  { name: "window", ...slot(160, 256), left: 1 },
  { name: "ledge", kinds: [SOUL, CACO], walls: [[700, -HALF, 700, 100]], parts: [{ box: [700, 100, 900, HALF], sector: { heightfloor: 200 }, open: true }], left: 1 },
  { name: "slit", ...slot(160, 212), left: 2 * PER_KIND, stay: 2 * PER_KIND },
  { name: "noflyers", ...slot(160, 256, { line: { blockfloaters: true } }), left: 2 * PER_KIND, stay: 2 * PER_KIND },
];
export const SPEC = { lanes: LANES, walkers: FLYERS, perKind: PER_KIND, width: WIDTH, ceiling: CEILING, place: (lane, kind, c, i) => [1000 + c * 130, -165 + i * 110] };
export const buildFlyersWad = (flag = "+FUA_SMARTCHASE") => wad([...lanesMapLumps("MAP01", SPEC), ...lanesDefinitions(flag, { lanes: LANES, walkers: FLYERS })]);
export const COUNTERS = LANES.map(laneCounter);
export const VANTAGES = [{ name: "room", at: { x: ROOM / 4, y: 1024, z: 0, angle: 0, pitch: 0 } }];

runScenarioIfMain(import.meta.url, () => ({ name: "smartchaseflyers", wad: buildFlyersWad(), maps: ["MAP01"], vantages: VANTAGES,
  counter: COUNTERS, sides: SIDES, holdTics: COUNT_AFTER_TICS + 70 }), compareCounter);
