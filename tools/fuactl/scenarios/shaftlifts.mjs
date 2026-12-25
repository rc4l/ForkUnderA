// [Doruk-Aksoy] Lifts whose floors and ceilings move past the edges of the openings they are seen through: exit 0 when their walls' textures ride with them, drawn lifted as after a full re-bake, whether a wall's moving edge is hidden behind the opening's or in view.
// [Doruk-Aksoy] NT2F's lifts showed the fault: with the edge hidden only the texture moves, which the lift shader left standing until the lift stopped.
//
// usage:  node scenarios/shaftlifts.mjs [port]
import { UdmfMap, wad, mapLumps } from "../src/udmf.mjs";
import { runScenarioIfMain, compareEachLaunch } from "../src/template.mjs";
import { SPECIAL } from "../src/doomnums.mjs";
import { acs0, callSpecial, PCD, AcsScript } from "../src/acs.mjs";
import { judgeMovers, START_SCRIPT } from "./manymovers.mjs";

export const ROOM = { heightfloor: 0, heightceiling: 128, texturefloor: "FLOOR4_8", textureceiling: "CEIL3_5", lightlevel: 192 };
export const FLOOR_TAG = 5, CEILING_TAG = 6, TRAVEL = 64, REST = 8;
// [Doruk-Aksoy] The shafts south to north, each starting at `floor` and `ceiling` with its tagged plane rising TRAVEL and back: a lower or an upper whose edge the room's planes hide all the way, show all the way, or show for half of it, and three whose moving flat is a thousand units out of sight.
// [Doruk-Aksoy] The last is a niche in the room's east wall, whose one-sided back wall is pegged to that floor.
export const SHAFTS = [
  { name: "lower, edge hidden", floor: 160, ceiling: 384, id: FLOOR_TAG },
  { name: "lower, edge in view", floor: 32, ceiling: 384, id: FLOOR_TAG },
  { name: "lower, edge crossing", floor: 96, ceiling: 384, id: FLOOR_TAG },
  { name: "lower far up, edge hidden", floor: 1200, ceiling: 1600, id: FLOOR_TAG },
  { name: "upper, edge hidden", floor: -160, ceiling: -96, id: CEILING_TAG },
  { name: "upper, edge in view", floor: -160, ceiling: 32, id: CEILING_TAG },
  { name: "upper, edge crossing", floor: -160, ceiling: -32, id: CEILING_TAG },
  { name: "upper far down, edge hidden", floor: -1600, ceiling: -1200, id: CEILING_TAG },
];
export const NICHE = { floor: -1200, ceiling: ROOM.heightceiling, id: FLOOR_TAG };
export const SHAFT_WIDTH = 112, SHAFT_SPACING = 128, FIRST_SHAFT = 1;
const EAST = 896, NORTH = 128 + (SHAFTS.length + 1) * SHAFT_SPACING, SHAFTS_X = [640, 768], NICHE_EAST = 1024;
export const VANTAGE = { x: 32, y: NORTH / 2, z: 0, angle: 0, pitch: 0 };

// [Doruk-Aksoy] The frames held still, by the first shaft's floor: the crossing shafts' edges in view, then hidden, each well away from both ends.
export const PAUSES = [
  { key: "edges", name: "with the crossing edges in view", holds: (s) => s?.floor >= 172 && s.floor <= 186 },
  { key: "hidden", name: "with the crossing edges hidden", holds: (s) => s?.floor >= 198 && s.floor <= 214 },
];

// [Doruk-Aksoy] A room with a row of shafts and a niche, each wall a door texture whose picture shows any shift in height, set moving by closed script START_SCRIPT.
export function buildShaftLiftsWad() {
  const m = new UdmfMap();
  const row = (i) => 64 + i * SHAFT_SPACING;
  const sector = (s) => ({ ...ROOM, heightfloor: s.floor, heightceiling: s.ceiling, id: s.id });
  const wall = { texturemiddle: "STARTAN2" };
  const room = m.sector(ROOM);
  // [Doruk-Aksoy] On the shafts' inner faces too, since a missing texture there is flooded, which bakes the wall again.
  const faces = () => ({ texturebottom: "BIGDOOR2", texturetop: "BIGDOOR2" });
  SHAFTS.forEach((s, i) => m.block(SHAFTS_X[0], row(i), SHAFTS_X[1], row(i) + SHAFT_WIDTH, sector(s), room, faces, faces));
  const niche = m.sector(sector(NICHE)), south = row(SHAFTS.length), north = south + SHAFT_WIDTH;
  m.wall(0, 0, 0, NORTH, room, wall);
  m.wall(0, NORTH, EAST, NORTH, room, wall);
  m.wall(EAST, NORTH, EAST, north, room, wall);
  m.opening(EAST, north, EAST, south, room, niche, {}, faces());
  m.wall(EAST, south, EAST, 0, room, wall);
  m.wall(EAST, 0, 0, 0, room, wall);
  const pegged = [{ texturemiddle: "BIGDOOR2" }, { dontpegbottom: true }];
  m.wall(EAST, north, NICHE_EAST, north, niche, ...pegged);
  m.wall(NICHE_EAST, north, NICHE_EAST, south, niche, ...pegged);
  m.wall(NICHE_EAST, south, EAST, south, niche, ...pegged);
  m.thing({ x: VANTAGE.x, y: VANTAGE.y, angle: 0, type: 1 });
  const all = (floor, ceiling) => [...callSpecial(floor, [FLOOR_TAG, 8, TRAVEL]), ...callSpecial(ceiling, [CEILING_TAG, 8, TRAVEL]), PCD.DELAYDIRECT, TRAVEL + REST];
  const start = new AcsScript().label("trip").emit(...all(SPECIAL.Floor_RaiseByValue, SPECIAL.Ceiling_RaiseByValue))
    .emit(...all(SPECIAL.Floor_LowerByValue, SPECIAL.Ceiling_LowerByValue)).jump(PCD.GOTO, "trip");
  return wad(mapLumps("MAP01", m, { behavior: acs0(start.words(), [], { open: false, number: START_SCRIPT }) }));
}

export async function judgeLaunch(c, inst, label) {
  return judgeMovers(c, label, { vantage: VANTAGE, sector: FIRST_SHAFT, pauses: PAUSES, prefix: "shaftlifts-" });
}

runScenarioIfMain(import.meta.url, () => ({ name: "shaftlifts", wad: buildShaftLiftsWad(), maps: ["MAP01"], sides: [{ name: "vk" }], judgeLaunch }), compareEachLaunch);
