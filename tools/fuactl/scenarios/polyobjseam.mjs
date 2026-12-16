// [Doruk-Aksoy] Two mirrored polyobject door halves closing in a corridor, as DnD's Ultimatum entrance does: exit 0 when a frame between tics draws the gap left between them as the room beyond, not the sky.
//
// usage:  node scenarios/polyobjseam.mjs [port]
import { UdmfMap, wad, mapLumps } from "../src/udmf.mjs";
import { runScenarioIfMain, compareSequence } from "../src/template.mjs";
import { SPECIAL, ENGINE_THING } from "../src/doomnums.mjs";
import { acs0, callSpecial, PCD } from "../src/acs.mjs";

const LIT = { heightfloor: 0, heightceiling: 160, texturefloor: "FLOOR4_8", textureceiling: "CEIL3_5", lightlevel: 255 };
const WALL = { texturemiddle: "STARTAN2" };
const FAR = { texturemiddle: "COMPBLUE" };

// [Doruk-Aksoy] Units each half slides a tic, Polyobj_Move's speed in eighths.
export const STEP = 16;

// [Doruk-Aksoy] A 96 by 32 box of BIGDOOR1 around (cx, cy), walked counter-clockwise so every face points out, its first face starting polyobject `po` (mirrored by `mirror`).
function doorTemplate(m, sector, cx, cy, po, mirror) {
  const [x0, x1, y0, y1] = [cx - 48, cx + 48, cy - 16, cy + 16];
  const faces = [[x0, y0, x1, y0], [x1, y0, x1, y1], [x1, y1, x0, y1], [x0, y1, x0, y0]];
  faces.forEach(([ax, ay, bx, by], i) => m.wall(ax, ay, bx, by, sector, { texturemiddle: "BIGDOOR1" },
    i === 0 ? { special: SPECIAL.Polyobj_StartLine, arg0: po, arg1: mirror } : {}));
  m.thing({ x: cx, y: cy, angle: po, type: ENGINE_THING.PolyAnchor });
}

// [Doruk-Aksoy] A hall south of a 32-deep corridor whose pockets reach 128 past its 192-wide doorway on each side, the two door halves meeting at x 0 in it, and a COMPBLUE room north of it that the gap shows.
// [Doruk-Aksoy] `open` starts the halves that far apart each, standing still, for the picture of a gap that is right by construction.
export function doorMap({ name = "MAP01", open = 0, behavior = null } = {}) {
  const m = new UdmfMap();
  const hall = m.sector(LIT), corridor = m.sector(LIT), beyond = m.sector({ ...LIT, heightceiling: 256 });
  m.wall(-96, 0, -96, 448, hall, WALL);
  m.opening(-96, 448, 96, 448, hall, corridor);
  m.wall(96, 448, 96, 0, hall, WALL);
  m.wall(96, 0, -96, 0, hall, WALL);
  m.wall(-224, 448, -224, 480, corridor, WALL);
  m.wall(-224, 480, -96, 480, corridor, WALL);
  m.opening(-96, 480, 96, 480, corridor, beyond, {}, {});
  m.wall(96, 480, 224, 480, corridor, WALL);
  m.wall(224, 480, 224, 448, corridor, WALL);
  m.wall(224, 448, 96, 448, corridor, WALL);
  m.wall(-96, 448, -224, 448, corridor, WALL);
  m.wall(-96, 480, -96, 1024, beyond, FAR);
  m.wall(-96, 1024, 96, 1024, beyond, FAR);
  m.wall(96, 1024, 96, 480, beyond, FAR);
  m.thing({ x: 0, y: 128, angle: 90, type: 1 });
  const tpl = m.room(1024, 0, 1536, 256, LIT, () => ({ side: WALL }));
  doorTemplate(m, tpl, 1152, 128, 1, 2);
  doorTemplate(m, tpl, 1408, 128, 2, 0);
  m.thing({ x: -48 - open, y: 464, angle: 1, type: ENGINE_THING.PolySpawn });
  m.thing({ x: 48 + open, y: 464, angle: 2, type: ENGINE_THING.PolySpawn });
  return mapLumps(name, m, { behavior });
}

// [Doruk-Aksoy] Closed script 2: the halves part 64 each way at STEP a tic, rest 12 tics once open, and close again, as Ultimatum's "Entrance Poly" does.
export const doorScript = (step = STEP) => acs0([...callSpecial(SPECIAL.Polyobj_Move, [1, step * 8, 128, 64]), PCD.DELAYDIRECT, 64 / step + 12,
  ...callSpecial(SPECIAL.Polyobj_Move, [1, step * 8, 0, 64]), PCD.TERMINATE], [], { open: false, number: 2 });

// [Doruk-Aksoy] MAP02 and MAP03 hold the halves still where half of the meeting tic and of the tic before it leave them.
export function buildPolyobjSeamWad({ step = STEP } = {}) {
  return wad([...doorMap({ behavior: doorScript(step) }), ...doorMap({ name: "MAP02", open: step / 2 }),
    ...doorMap({ name: "MAP03", open: (3 * step) / 2 })]);
}

// [Doruk-Aksoy] Held tics from the puke until the halves meet: 64 / STEP to part, the rest, 64 / STEP to close.
export const MEET_TIC = 23;

export const VANTAGES = [{ name: "seam", at: { x: 0, y: 360, z: 0, angle: 90, pitch: 0 } }];

// [Doruk-Aksoy] Lets `n` held tics through, each a game tic's worth apart.
const stepTics = (n) => Array.from({ length: n }, () => ["fua_debug_steptic", 60]).flat();

// [Doruk-Aksoy] A tic entered at fraction 0, then the frame half way through it, where a mesh baked once a tic still shows the tic's first frame.
const halfOf = ["fua_debug_ticfrac 0", ...stepTics(1), 300, "fua_debug_ticfrac 500", 400];

// [Doruk-Aksoy] Puke and step under fua_debug_holdtics, which runs no UpdateInterpolations between steps as sim.pause's paused tics do; then the still maps.
export const STEPS = [
  { name: "before", commands: ["fua_debug_holdtics 1", 200, "puke 2", ...stepTics(MEET_TIC - 2), ...halfOf] },
  { name: "meet", commands: halfOf },
  { name: "still48", commands: ["fua_debug_holdtics 0", "map MAP03", 2500, VANTAGES[0].at, 500] },
  { name: "still16", commands: ["map MAP02", 2500, VANTAGES[0].at, 500] },
];

// [Doruk-Aksoy] The doorway, where a stale mesh draws the gap a tic early and a dropped last tic draws it shut, and a BSP left at the tic's end culls what shows between the halves.
const DOOR = [0.25, 0.1, 0.75, 0.9];
export const BOXES = { MAP01: {
  before: { box: DOOR, ceiling: 1, pair: ["before", "still48"] },
  meet: { box: DOOR, ceiling: 1, pair: ["meet", "still16"] },
} };

runScenarioIfMain(import.meta.url, () => ({ name: "polyobjseam", wad: buildPolyobjSeamWad(), maps: ["MAP01"],
  vantages: VANTAGES, boxes: BOXES, steps: STEPS }), compareSequence);
