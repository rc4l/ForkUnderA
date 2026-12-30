// [rc4l] A reflective floor in front of a raised block, UZDoom against ours: exit 0 when Vulkan paints the block's reflection where UZDoom does, set by Sector_SetPlaneReflection (MAP01) and by the UDMF floor_reflect key (MAP02), and things standing on it show there too (MAP03), as a thing among mirrors faces the view (MAP04) a floor thousands of units wide shows whole (MAP05) and a floor seen in a wall mirror reflects there too (MAP06).
//
// usage:  node scenarios/planemirror.mjs [port]
import { UdmfMap, wad, mapLumps } from "../src/udmf.mjs";
import { acs0, callSpecial, PCD } from "../src/acs.mjs";
import { runScenarioIfMain } from "../src/template.mjs";
import { SPECIAL } from "../src/doomnums.mjs";

const FLOOR_TAG = 7;

// [Doruk-Aksoy] Sector_SetPlaneReflection's 160 as the fraction UDMF's floor_reflect key takes.
export const FLOOR_REFLECT = 160 / 255;

// [Doruk-Aksoy] The room with its mirror floor; floorKeys are the floor sector's extra keys.
export function buildRoom(floorKeys = {}) {
  const m = new UdmfMap();
  const room = m.room(0, 0, 1024, 1024, { heightfloor: 0, heightceiling: 256, texturefloor: "FLAT1", textureceiling: "CEIL3_5",
    lightlevel: 200, id: FLOOR_TAG, ...floorKeys }, () => ({ side: { texturemiddle: "STARTAN2" } }));
  // [rc4l] A bright block standing on the mirror, whose reflection hangs below it.
  m.block(384, 640, 640, 768, { heightfloor: 96, heightceiling: 256, texturefloor: "FLAT14", textureceiling: "CEIL3_5",
    lightlevel: 200 }, room, () => ({ texturebottom: "COMPBLUE" }));
  m.thing({ x: 512, y: 200, angle: 90, type: 1 });
  return m;
}

// [Doruk-Aksoy] Still things on the mirror before the block, a candelabra, a green column and a techno pillar, whose sprites the shader turns.
export const STANDING = [{ x: 430, y: 480, type: 35 }, { x: 512, y: 520, type: 30 }, { x: 594, y: 480, type: 48 }];

export function buildThingsRoom() {
  const m = buildRoom({ floor_reflect: FLOOR_REFLECT });
  for (const t of STANDING) m.thing({ angle: 270, ...t });
  return m;
}

// [Doruk-Aksoy] The report's room, four mirror walls round a thing on a faintly reflective floor, where the thing seen directly once took a mirror's turn and stood edge-on.
export function buildMirrorBox(floorKeys = { floor_reflect: 0.07 }) {
  const m = new UdmfMap();
  m.room(384, 236, 640, 492, { heightfloor: 0, heightceiling: 128, texturefloor: "FLAT1", textureceiling: "CEIL3_5", lightlevel: 200, ...floorKeys },
    () => ({ line: { special: SPECIAL.Line_Mirror }, side: { texturemiddle: "STARTAN2" } }));
  m.thing({ x: 512, y: 300, angle: 60, type: 1 });
  m.thing({ x: 567, y: 395, angle: 270, type: 30 });
  return m;
}

// [Doruk-Aksoy] A floor reaching far before and behind the eye, whose own depth is written just behind it and must never win against it.
export function buildWideRoom() {
  const m = new UdmfMap();
  m.room(-4096, -4096, 4096, 4096, { heightfloor: 0, heightceiling: 256, texturefloor: "FLAT1", textureceiling: "CEIL3_5", lightlevel: 200, floor_reflect: 0.07 },
    () => ({ side: { texturemiddle: "STARTAN2" } }));
  m.thing({ x: 512, y: 200, angle: 90, type: 1 });
  return m;
}

// [Doruk-Aksoy] A wall mirror close before the eye, whose picture shows the reflective floor, a blue wall far behind and two things standing before it.
export function buildFloorInMirror() {
  const m = new UdmfMap();
  m.room(0, -600, 1024, 400, { heightfloor: 0, heightceiling: 256, texturefloor: "FLAT1", textureceiling: "CEIL3_5", lightlevel: 200, floor_reflect: FLOOR_REFLECT },
    (edge) => edge === "north" ? { line: { special: SPECIAL.Line_Mirror }, side: { texturemiddle: "STARTAN2" } } : { side: { texturemiddle: edge === "south" ? "COMPBLUE" : "STARTAN2" } });
  m.thing({ x: 512, y: 200, angle: 90, type: 1 });
  for (const t of [{ x: 420, y: 60, type: 30 }, { x: 620, y: 60, type: 48 }]) m.thing({ angle: 90, ...t });
  return m;
}

export function buildPlaneMirrorWad() {
  const script = acs0([...callSpecial(SPECIAL.Sector_SetPlaneReflection, [FLOOR_TAG, 160, 0]), PCD.TERMINATE]);
  return wad([...mapLumps("MAP01", buildRoom(), { behavior: script }),
    ...mapLumps("MAP02", buildRoom({ floor_reflect: FLOOR_REFLECT })), ...mapLumps("MAP03", buildThingsRoom()),
    ...mapLumps("MAP04", buildMirrorBox()), ...mapLumps("MAP05", buildWideRoom()), ...mapLumps("MAP06", buildFloorInMirror())]);
}

// [rc4l] From the south, looking down at the floor in front of the block.
// [Doruk-Aksoy] And aslant to the mirror room's walls, whose reflections then face other ways than the view does.
export const VANTAGES = [{ name: "front", at: { x: 512, y: 300, z: 0, angle: 90, pitch: 20 } }, { name: "aslant", at: { x: 512, y: 300, z: 0, angle: 60, pitch: 0 } }];

// [rc4l] The floor between the eye and the block, where the block's reflection is.
const MIRROR = { mirror: { box: [0.3, 0.55, 0.7, 0.85], ceiling: 4, vantage: "front" } };
// [Doruk-Aksoy] Where the candelabra's and the techno pillar's reflections stand on the floor, tight, since a box of mostly bare floor passes without them.
const REFLECTED = { candelabra: { box: [0.325, 0.5, 0.385, 0.61], ceiling: 2, vantage: "front" }, pillar: { box: [0.615, 0.56, 0.66, 0.79], ceiling: 2, vantage: "front" } };
// [Doruk-Aksoy] The thing the view is centred on, its foot, which is sunk a little and hidden by the reflective floor, and the foot of its reflection in a wall.
const THING = { thing: { box: [0.445, 0.43, 0.555, 0.65], ceiling: 4, vantage: "aslant" }, foot: { box: [0.44, 0.73, 0.56, 0.82], ceiling: 4, vantage: "aslant" },
  mirroredFoot: { box: [0.345, 0.6, 0.395, 0.63], ceiling: 4, vantage: "aslant" } };
const WIDE = { ahead: { box: [0.05, 0.4, 0.95, 0.98], ceiling: 2, vantage: "front" }, level: { box: [0.05, 0.52, 0.95, 0.98], ceiling: 2, vantage: "aslant" } };
// [Doruk-Aksoy] The floor inside the wall mirror, where the column's, the player's and the pillar's reflections hang.
const NESTED = { floorInMirror: { box: [0.25, 0.34, 0.75, 0.5], ceiling: 1.5, vantage: "front" } };
export const BOXES = { MAP01: MIRROR, MAP02: MIRROR, MAP03: { ...MIRROR, ...REFLECTED }, MAP04: THING, MAP05: WIDE, MAP06: NESTED };

runScenarioIfMain(import.meta.url, () => ({ name: "planemirror", wad: buildPlaneMirrorWad(), maps: ["MAP01", "MAP02", "MAP03", "MAP04", "MAP05", "MAP06"],
  vantages: VANTAGES, boxes: BOXES }));
