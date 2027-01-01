// [Doruk-Aksoy] A visual line portal (Line_SetPortal type 0) on a one-sided wall, UZDoom against ours: exit 0 when the wall shows the far room through it, as UZDoom's HWLineToLinePortal draws it, rather than its own texture.
// [Doruk-Aksoy] MAP01's destination faces the portal, so the eye only moves; MAP02's is the far room's west wall, so it turns a quarter as well.
//
// usage:  node scenarios/lineportal.mjs [port]
import { UdmfMap, wad, mapLumps } from "../src/udmf.mjs";
import { runScenarioIfMain } from "../src/template.mjs";
import { THING, SPECIAL } from "../src/doomnums.mjs";

// [Doruk-Aksoy] The portal line's id and its destination's.
export const PORTAL_ID = 1;
export const DEST_ID = 2;
const YARD = { heightfloor: 0, heightceiling: 256, texturefloor: "FLOOR4_8", textureceiling: "CEIL3_5", lightlevel: 192 };
const WALL = { side: { texturemiddle: "STARTAN2" } };
// [Doruk-Aksoy] The far room looks nothing like the portal wall's own STARTAN2.
const FAR_ROOM = { heightfloor: 0, heightceiling: 256, texturefloor: "FLOOR0_1", textureceiling: "CEIL5_1", lightlevel: 255 };
const FAR_WALL = { side: { texturemiddle: "BRICK1" } };

// [Doruk-Aksoy] The yard's north wall shows the far room through its `destEdge` wall.
export function buildLinePortalMap(destEdge) {
  const m = new UdmfMap();
  m.room(0, 0, 1024, 1024, YARD, (e) => (e === "north"
    ? { ...WALL, line: { special: SPECIAL.Line_SetPortal, id: PORTAL_ID, arg0: DEST_ID, arg1: PORTAL_ID, arg2: 0, arg3: 0 } } : WALL));
  m.room(4000, 0, 5024, 1024, FAR_ROOM, (e) => (e === destEdge ? { ...FAR_WALL, line: { id: DEST_ID } } : FAR_WALL));
  // [Doruk-Aksoy] A pillar off the far room's centre, drawn through the portal, which a wrong turn would move.
  m.thing({ x: 4250, y: 760, angle: 0, type: THING.TechPillar });
  m.thing({ x: 512, y: 128, angle: 90, type: 1 });
  return m;
}

export function buildLinePortalWad() {
  return wad([...mapLumps("MAP01", buildLinePortalMap("south")), ...mapLumps("MAP02", buildLinePortalMap("west"))]);
}

// [Doruk-Aksoy] At the yard's south end facing the portal wall.
export const VANTAGES = [{ name: "portal", at: { x: 512, y: 128, z: 0, angle: 90, pitch: 0 } }];
// [Doruk-Aksoy] The wall's middle, inside its edges and between floor and ceiling.
export const WALL_BOX = [0.25, 0.3, 0.75, 0.55];
export const BOXES = {
  MAP01: { portal: { box: WALL_BOX, ceiling: 3, vantage: "portal" } },
  MAP02: { portal: { box: WALL_BOX, ceiling: 3, vantage: "portal" } },
};
export const SIDES = [{ name: "uz", uzdoom: true }, { name: "vk" }];

runScenarioIfMain(import.meta.url, () => ({ name: "lineportal", wad: buildLinePortalWad(), maps: ["MAP01", "MAP02"], vantages: VANTAGES, boxes: BOXES, sides: SIDES }));
