// [rc4l] A polyobject a script slides after the level is baked, UZDoom against ours: exit 0 when Vulkan draws it where it moved to, not where it was baked.
//
// usage:  node scenarios/polyobjmove.mjs [port]
import { UdmfMap, wad, mapLumps } from "../src/udmf.mjs";
import { runScenarioIfMain } from "../src/template.mjs";
import { SPECIAL, ENGINE_THING } from "../src/doomnums.mjs";
import { acs0, callSpecial, PCD } from "../src/acs.mjs";

const ROOM = { heightfloor: 0, heightceiling: 256, texturefloor: "FLOOR4_8", textureceiling: "CEIL3_5", lightlevel: 255 };

// [Doruk-Aksoy] The order numbers MAP02's explicit lines give the box's four faces, skipping 1 as Penthouse's poly 13 does, which UZDoom sorts and ours refused.
export const EXPLICIT_ORDERS = [2, 3, 4, 7];

// [rc4l] One map: the polyobject from a start line, or from explicit lines numbered EXPLICIT_ORDERS when explicit.
function polyobjMap(explicit) {
  const m = new UdmfMap();
  m.room(0, 0, 768, 512, ROOM, () => ({ side: { texturemiddle: "STARTAN2" } }));
  m.thing({ x: 384, y: 96, angle: 90, type: 1 });
  // [rc4l] The polyobject's template, a 128 by 8 box walked counter-clockwise so every face points out, in a room of its own.
  const tpl = m.room(1024, 0, 1280, 256, ROOM, () => ({ side: { texturemiddle: "STARTAN2" } }));
  const side = { texturemiddle: "BIGDOOR1" };
  const faces = [[1088, 124, 1216, 124], [1216, 124, 1216, 132], [1216, 132, 1088, 132], [1088, 132, 1088, 124]];
  faces.forEach(([x1, y1, x2, y2], i) => {
    const line = explicit ? { special: SPECIAL.Polyobj_ExplicitLine, arg0: 1, arg1: EXPLICIT_ORDERS[i] }
      : i === 0 ? { special: SPECIAL.Polyobj_StartLine, arg0: 1 } : undefined;
    m.wall(x1, y1, x2, y2, tpl, side, line);
  });
  m.thing({ x: 1152, y: 128, angle: 1, type: ENGINE_THING.PolyAnchor });
  // [rc4l] Spawned left of the player's line of sight, its south face toward them.
  m.thing({ x: 256, y: 384, angle: 1, type: ENGINE_THING.PolySpawn });
  // [rc4l] Closed script 2: six tics after it is run, the polyobject slides 256 east.
  // [Doruk-Aksoy] At 32 a tic, done 14 tics in, well before the capture 25 tics in; at 8 a tic it was still moving there, and a busy machine caught another tic of it.
  const behavior = acs0([PCD.DELAYDIRECT, 6, ...callSpecial(SPECIAL.Polyobj_Move, [1, 255, 0, 256]), PCD.TERMINATE],
    [], { open: false, number: 2 });
  return mapLumps(explicit ? "MAP02" : "MAP01", m, { behavior });
}

export function buildPolyobjMoveWad() {
  return wad([...polyobjMap(false), ...polyobjMap(true)]);
}

export const VANTAGES = [{ name: "door", at: { x: 384, y: 96, z: 0, angle: 90, pitch: 0 } }];

// [rc4l] Where the door was and where it went, so drawing it at either place alone fails.
const DOOR = { door: { box: [0.15, 0.25, 0.85, 0.75], ceiling: 6 } };
export const BOXES = { MAP01: DOOR, MAP02: DOOR };

export const SIDES = [{ name: "uz", uzdoom: true, commands: ["puke 2"] }, { name: "vk", commands: ["puke 2"] }];

runScenarioIfMain(import.meta.url, () => ({ name: "polyobjmove", wad: buildPolyobjMoveWad(), maps: ["MAP01", "MAP02"],
  vantages: VANTAGES, boxes: BOXES, sides: SIDES, pinTics: true }));
