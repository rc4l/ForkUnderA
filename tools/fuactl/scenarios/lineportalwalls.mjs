// [Doruk-Aksoy] Line portal windows and the walls around them, UZDoom against ours: exit 0 when a window is cut to its far room, follows sectors that move after the load, opens in a two-sided line, and joins the next window along the wall.
//
// usage:  node scenarios/lineportalwalls.mjs [port]
import { UdmfMap, wad, mapLumps } from "../src/udmf.mjs";
import { acs0, callSpecial, PCD } from "../src/acs.mjs";
import { runScenarioIfMain } from "../src/template.mjs";
import { THING, SPECIAL } from "../src/doomnums.mjs";

export const PORTAL_ID = 1;
export const DEST_ID = 2;
// [Doruk-Aksoy] The second pair, for two windows side by side.
export const PORTAL_ID2 = 3;
export const DEST_ID2 = 4;
// [Doruk-Aksoy] The tag of the sector a map's script moves.
export const MOVER = 9;
export const FAR_X = 4000;
const YARD = { heightfloor: 0, heightceiling: 256, texturefloor: "FLOOR4_8", textureceiling: "CEIL3_5", lightlevel: 192 };
const FAR_ROOM = { heightfloor: 0, heightceiling: 256, texturefloor: "FLOOR0_1", textureceiling: "CEIL5_1", lightlevel: 255 };
// [Doruk-Aksoy] A far room shorter than the yard at both ends, so its window has a wall above and below it.
export const SHORT = { heightfloor: 64, heightceiling: 160 };
const WALL = { side: { texturemiddle: "STARTAN2" } };
const PORTAL_SIDE = { texturetop: "COMPBLUE", texturemiddle: "STARTAN2", texturebottom: "STARG3" };
const FAR_WALL = { side: { texturemiddle: "BRICK1" } };
const portalTo = (dest, id) => ({ special: SPECIAL.Line_SetPortal, id, arg0: dest, arg1: id, arg2: 0, arg3: 0 });

function addStart(m) {
  m.thing({ x: 512, y: 128, angle: 90, type: 1 });
}

// [Doruk-Aksoy] The yard's whole north wall onto the far room's south wall, either sector's fields changed.
export function buildWallMap({ yard = {}, far = {} } = {}) {
  const m = new UdmfMap();
  m.room(0, 0, 1024, 1024, { ...YARD, ...yard }, (e) => (e === "north" ? { side: PORTAL_SIDE, line: portalTo(DEST_ID, PORTAL_ID) } : WALL));
  m.room(FAR_X, 0, FAR_X + 1024, 1024, { ...FAR_ROOM, ...far }, (e) => (e === "south" ? { ...FAR_WALL, line: { id: DEST_ID } } : FAR_WALL));
  m.thing({ x: FAR_X + 250, y: 760, angle: 0, type: THING.TechPillar });
  addStart(m);
  return m;
}

// [Doruk-Aksoy] A solid triangle on the destination line's near side, whose slanted wall runs from the line's west end across the moved eye's view of it.
export const WEDGE = [[FAR_X + 256, 416], [FAR_X + 352, 416], [FAR_X + 256, 512]];

// [Doruk-Aksoy] A window in a two-sided line standing free in the yard, onto one standing free in the far room; `grate` hangs a middle texture on the window and on the destination's near side.
export function buildTwoSidedMap(grate = false) {
  const m = new UdmfMap();
  const yard = m.room(0, 0, 1024, 1024, YARD, () => WALL);
  const far = m.room(FAR_X, 0, FAR_X + 1024, 1024, FAR_ROOM, () => FAR_WALL);
  const mid = grate ? { texturemiddle: "MIDGRATE" } : {};
  m.opening(256, 640, 768, 640, yard, yard, mid, {}, portalTo(DEST_ID, PORTAL_ID));
  m.opening(FAR_X + 768, 512, FAR_X + 256, 512, far, far, {}, mid, { id: DEST_ID });
  WEDGE.forEach(([x, y], i) => { const [bx, by] = WEDGE[(i + 1) % WEDGE.length]; m.wall(x, y, bx, by, far, { texturemiddle: "COMPBLUE" }); });
  m.thing({ x: FAR_X + 400, y: 760, angle: 0, type: THING.TechPillar });
  addStart(m);
  return m;
}

// [Doruk-Aksoy] The yard's north wall as two windows end to end onto the two halves of the far room's south wall.
export function buildSideBySideMap() {
  const m = new UdmfMap();
  const yard = m.sector(YARD), far = m.sector(FAR_ROOM);
  const wall = (x1, y1, x2, y2, sector, look, line) => m.wall(x1, y1, x2, y2, sector, look.side, line);
  wall(0, 0, 0, 1024, yard, WALL);
  wall(0, 1024, 512, 1024, yard, { side: PORTAL_SIDE }, portalTo(DEST_ID, PORTAL_ID));
  wall(512, 1024, 1024, 1024, yard, { side: PORTAL_SIDE }, portalTo(DEST_ID2, PORTAL_ID2));
  wall(1024, 1024, 1024, 0, yard, WALL);
  wall(1024, 0, 0, 0, yard, WALL);
  wall(FAR_X, 0, FAR_X, 1024, far, FAR_WALL);
  wall(FAR_X, 1024, FAR_X + 1024, 1024, far, FAR_WALL);
  wall(FAR_X + 1024, 1024, FAR_X + 1024, 0, far, FAR_WALL);
  wall(FAR_X + 1024, 0, FAR_X + 512, 0, far, FAR_WALL, { id: DEST_ID2 });
  wall(FAR_X + 512, 0, FAR_X, 0, far, FAR_WALL, { id: DEST_ID });
  // [Doruk-Aksoy] On the line where the two halves meet, so a seam between the windows would cut it.
  m.thing({ x: FAR_X + 512, y: 760, angle: 0, type: THING.TechPillar });
  addStart(m);
  return m;
}

// [Doruk-Aksoy] An OPEN script that moves MOVER a few tics after the load, so the level is drawn once before.
const FAST = 248;
const movers = (...specials) => acs0([PCD.DELAYDIRECT, 3, ...specials.flatMap(([special, by]) => callSpecial(special, [MOVER, FAST, by])), PCD.TERMINATE]);

export function buildLinePortalWallsWad() {
  return wad([
    ...mapLumps("MAP01", buildWallMap({ far: SHORT })),
    ...mapLumps("MAP02", buildWallMap({ far: { id: MOVER } }), {
      behavior: movers([SPECIAL.Floor_RaiseByValue, SHORT.heightfloor], [SPECIAL.Ceiling_LowerByValue, YARD.heightceiling - SHORT.heightceiling]) }),
    ...mapLumps("MAP03", buildWallMap({ yard: { id: MOVER, heightceiling: 128 } }), { behavior: movers([SPECIAL.Ceiling_RaiseByValue, 128]) }),
    ...mapLumps("MAP04", buildTwoSidedMap()),
    ...mapLumps("MAP05", buildTwoSidedMap(true)),
    ...mapLumps("MAP06", buildSideBySideMap()),
  ]);
}

export const VANTAGES = [
  // [Doruk-Aksoy] Off y 128, where rows of the wall below the window land on a texel edge that Linux OpenGL rounds the other way, portal or not.
  { name: "front", at: { x: 512, y: 133, z: 0, angle: 90, pitch: 0 } },
  { name: "side", at: { x: 300, y: 200, z: 0, angle: 75, pitch: 0 } },
];
// [Doruk-Aksoy] From the front: the wall above a short far room's window, the window, and the wall below it.
const CUT = {
  upper: { box: [0.25, 0.3, 0.75, 0.345], ceiling: 3, vantage: "front" },
  window: { box: [0.25, 0.39, 0.75, 0.465], ceiling: 3, vantage: "front" },
  lower: { box: [0.25, 0.485, 0.75, 0.535], ceiling: 3, vantage: "front" },
};
const WHOLE = { front: { box: [0.25, 0.3, 0.75, 0.53], ceiling: 3, vantage: "front" }, side: { box: [0.35, 0.3, 0.75, 0.53], ceiling: 3, vantage: "side" } };
const FREE = { front: { box: [0.28, 0.2, 0.72, 0.55], ceiling: 3, vantage: "front" }, side: { box: [0.3, 0.2, 0.7, 0.55], ceiling: 3, vantage: "side" } };
export const BOXES = { MAP01: CUT, MAP02: CUT, MAP03: WHOLE, MAP04: FREE, MAP05: FREE, MAP06: WHOLE };
export const SIDES = [{ name: "uz", uzdoom: true }, { name: "vk" }];

runScenarioIfMain(import.meta.url, () => ({ name: "lineportalwalls", wad: buildLinePortalWallsWad(), maps: Object.keys(BOXES), vantages: VANTAGES, boxes: BOXES, sides: SIDES }));
