// [Doruk-Aksoy] What a line portal's far side opens onto, UZDoom against ours: exit 0 when a window shows the far room's skybox, reflective floor, stacked room and mirror, a skybox shows its own window, and a mirror shows one.
//
// usage:  node scenarios/lineportalviews.mjs [port]
import { UdmfMap, wad, mapLumps, pk3 } from "../src/udmf.mjs";
import { runScenarioIfMain } from "../src/template.mjs";
import { THING, SPECIAL } from "../src/doomnums.mjs";
import { stack } from "./skyboxstack.mjs";

export const PORTAL_ID = 1, DEST_ID = 2;
export const SIZE = 1024, FAR_X = 4000, UPPER_X = 8000, SKY_X = 12000;
// [Doruk-Aksoy] A wall of its own on each side of the far rooms, so a view turned or mirrored wrongly shows another one.
export const FAR_WALLS = { north: "BRICK1", south: "COMPBLUE", east: "WOOD1", west: "SP_HOT1" };
const FAR_ROOM = { heightfloor: 0, heightceiling: 256, texturefloor: "FLOOR0_1", textureceiling: "CEIL5_1", lightlevel: 255 };
const PORTAL = { special: SPECIAL.Line_SetPortal, id: PORTAL_ID, arg0: DEST_ID, arg1: PORTAL_ID, arg2: 0, arg3: 0 };
const MIRROR = { special: SPECIAL.Line_Mirror };

// [Doruk-Aksoy] A square room at x whose edges take the lines given, with a pillar off its middle.
function farRoom(m, x, look, lines = {}) {
  m.room(x, 0, x + SIZE, SIZE, { ...FAR_ROOM, ...look }, (e) => ({ side: { texturemiddle: FAR_WALLS[e] }, line: lines[e] ?? {} }));
  m.thing({ x: x + 330, y: 620, angle: 90, type: THING.TechPillar });
}

// [Doruk-Aksoy] A yard whose `yard` edges take the lines given, under a skybox when sky; the far room, entered by its west wall and so turned a quarter, changed by `far` and `farLines`; one stacked over it when upper; and a skybox room, a window for its north wall when skyPortal.
export function buildLinePortalViewsMap({ yard = { north: PORTAL }, sky = false, far = {}, farLines = {}, upper = false, skybox = false, skyPortal = false }) {
  const m = new UdmfMap();
  m.room(0, 0, SIZE, SIZE, { heightfloor: 0, heightceiling: sky ? 128 : 256, texturefloor: "FLOOR4_8", textureceiling: sky ? "F_SKY1" : "CEIL3_5", lightlevel: 192 },
    (e) => ({ side: { texturemiddle: "STARTAN2" }, line: yard[e] ?? {} }));
  farRoom(m, FAR_X, far, { west: { id: DEST_ID }, ...farLines });
  if (upper) {
    farRoom(m, UPPER_X, { heightfloor: 256, heightceiling: 512, texturefloor: "FLAT14", textureceiling: "FLAT14" });
    stack(m, 1, FAR_X + 64, UPPER_X + 64);
  }
  if (skybox) {
    farRoom(m, SKY_X, { heightceiling: 384 }, skyPortal ? { north: PORTAL } : {});
    // [Doruk-Aksoy] Off the room's middle, so a view from the wrong place is off too.
    m.thing({ x: SKY_X + 600, y: 760, height: 128, angle: 0, type: THING.SkyViewpoint });
  }
  m.thing({ x: 440, y: 200, angle: 90, type: 1 });
  return m;
}

export const CASES = {
  MAP01: { far: { textureceiling: "F_SKY1" }, skybox: true },
  MAP02: { far: { floor_reflect: 0.6 } },
  MAP03: { upper: true },
  MAP04: { yard: {}, sky: true, far: { heightceiling: 384 }, skybox: true, skyPortal: true },
  MAP05: { farLines: { east: MIRROR } },
  MAP06: { yard: { north: MIRROR, south: PORTAL } },
};

export function buildLinePortalViewsWad() {
  return pk3(Object.entries(CASES).map(([map, c]) => ({ name: `maps/${map}.wad`, data: wad(mapLumps(map, buildLinePortalViewsMap(c))) })));
}

// [Doruk-Aksoy] Near enough that the north wall fills the frame across, looking a little up; so far along it that its near end is behind the eye; and close to it looking down at the far floor.
export const VANTAGES = [
  { name: "square", at: { x: 440, y: 640, z: 0, angle: 90, pitch: -12 } },
  { name: "aslant", at: { x: 440, y: 640, z: 0, angle: 65, pitch: -12 } },
  { name: "along", at: { x: 440, y: 640, z: 0, angle: 40, pitch: -12 } },
  { name: "down", at: { x: 440, y: 900, z: 0, angle: 90, pitch: 20 } },
  { name: "down-aslant", at: { x: 440, y: 900, z: 0, angle: 75, pitch: 20 } },
];
const boxesOf = (names, box) => Object.fromEntries(names.map((v) => [v, { box, ceiling: 1.5, vantage: v }]));
// [Doruk-Aksoy] The window, or the sky over the yard's low wall, or the far floor seen past the window's foot.
const WINDOW = boxesOf(["square", "aslant"], [0.02, 0.05, 0.98, 0.6]);
const SKY = boxesOf(["square", "aslant"], [0.02, 0.05, 0.98, 0.42]);
const FLOOR = boxesOf(["down", "down-aslant"], [0.02, 0.2, 0.98, 0.42]);
export const BOXES = { MAP01: { ...WINDOW, ...boxesOf(["along"], [0.02, 0.05, 0.98, 0.6]) }, MAP02: FLOOR, MAP03: WINDOW, MAP04: SKY, MAP05: WINDOW, MAP06: WINDOW };
export const SIDES = [{ name: "uz", uzdoom: true }, { name: "vk" }];

runScenarioIfMain(import.meta.url, () => ({ name: "lineportalviews", wad: buildLinePortalViewsWad(), maps: Object.keys(CASES), vantages: VANTAGES, boxes: BOXES, sides: SIDES }));
