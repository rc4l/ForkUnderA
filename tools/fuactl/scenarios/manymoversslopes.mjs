// [Doruk-Aksoy] Sloped platforms sliding along their slopes (MAP01), translucent 3D slabs rising and falling (MAP02) and a translucent slab rising past a still one (MAP03): exit 0 when their floors are lifted by the level's vertex shader rather than baked again each frame, as ZDCMP2's boss arena re-baked its sliding slopes and its half-translucent 3D floors, and a frame paused mid-move, lifted and then settled, matches the same frame after fua_mesh_rebuild bakes everything where it stands, blended in the order the lifted heights give.
//
// usage:  node scenarios/manymoversslopes.mjs [port]
import { UdmfMap, wad, mapLumps, pk3, float } from "../src/udmf.mjs";
import { runScenarioIfMain, compareEachLaunch } from "../src/template.mjs";
import { SPECIAL } from "../src/doomnums.mjs";
import { acs0, callSpecial, PCD, AcsScript } from "../src/acs.mjs";
import { judgeMovers, START_SCRIPT } from "./manymovers.mjs";
import * as movers3d from "./manymovers3d.mjs";

const ROOM = { heightfloor: 0, heightceiling: 384, texturefloor: "FLOOR4_8", textureceiling: "CEIL3_5", lightlevel: 192 };
export const SLOPE_TAG = 5, GRID = 4, SIZE = 128, SPACING = 256;
// [Doruk-Aksoy] A platform's centre height as the map starts, which it slides down to the room's floor and back from.
export const SLOPE_CENTRE = 64;
// [Doruk-Aksoy] How far a platform rises along x for each unit east, so its far edge stands 32 above its near one.
export const SLOPE_RISE = 0.25;
// [Doruk-Aksoy] The first platform's sector, after the room's, and the centre heights between which it is well away from where it was baked.
export const SLOPE_SECTOR = 1, MID_TRAVEL = [16, 48];
// [Doruk-Aksoy] Standing on a ledge west of the platforms, looking down at their slopes.
export const VANTAGE = { x: 272, y: 576, z: 96, angle: 0, pitch: 14 };

// [Doruk-Aksoy] The UDMF floor plane keys of a floor through height z at x = cx rising by rise for each unit east.
export function slopedFloor(cx, z, rise) {
  const k = 1 / Math.sqrt(1 + rise * rise);
  const a = -rise * k, c = k;
  return { floorplane_a: float(a), floorplane_b: float(0), floorplane_c: float(c), floorplane_d: float(-(a * cx + c * z)) };
}

// [Doruk-Aksoy] A room with GRID x GRID sloped platforms tagged SLOPE_TAG, which closed script 2 sets sliding to the room's floor and back without end, and a ledge west of them for the player.
export function buildSlopesWad() {
  const m = new UdmfMap();
  const room = m.room(0, 0, 1536, 1152, ROOM, () => ({ side: { texturemiddle: "STARTAN2" } }));
  for (let i = 0; i < GRID; i++)
    for (let j = 0; j < GRID; j++) {
      const x = 448 + i * SPACING, y = 128 + j * SPACING;
      m.block(x, y, x + SIZE, y + SIZE, { ...ROOM, heightfloor: SLOPE_CENTRE, texturefloor: "FLAT14", id: SLOPE_TAG, ...slopedFloor(x + SIZE / 2, SLOPE_CENTRE, SLOPE_RISE) },
        room, () => ({ texturebottom: "REDWALL" }), () => ({}));
    }
  m.block(32, 448, 288, 704, { ...ROOM, heightfloor: VANTAGE.z }, room, () => ({ texturebottom: "STARTAN2" }));
  m.thing({ x: VANTAGE.x, y: VANTAGE.y, angle: 0, type: 1 });
  const start = [...callSpecial(SPECIAL.Plat_PerpetualRaise, [SLOPE_TAG, 8, 4]), PCD.TERMINATE];
  return wad(mapLumps("MAP01", m, { behavior: acs0(start, [], { open: false, number: START_SCRIPT }) }));
}

// [Doruk-Aksoy] The translucent slabs' alpha, half as ZDCMP2's arena has it.
export const SLAB_ALPHA = 128;

// [Doruk-Aksoy] MAP03's pits, the moving slab's tag, and the still and moving slabs' bottoms and tops, the mover rising by MOVER_RISE from wholly below the still slab to wholly above it.
export const CROSS_TAG = 8, MOVER_TAG = 9, STILL_SLAB = [60, 64], MOVER_SLAB = [20, 28], MOVER_RISE = 64;
// [Doruk-Aksoy] The moving slab's control sector, after the room's, the pits' and the ledge's, its holder's coming first.
export const CROSS_SECTOR = GRID * GRID + 3;
// [Doruk-Aksoy] The moving slab's bottoms at which it stands wholly above the still slab, which it was baked wholly below.
export const ABOVE_STILL = [72, 80];

// [Doruk-Aksoy] MAP03's floors baked again a frame at most: a face hidden while the slabs overlap, as UZDoom hides it, bakes once as they part, so all four of a mover's in each pit once in the 240 frames counted.
export const CROSS_REBUILT_CEILING = GRID * GRID * 4 / 240;

// [Doruk-Aksoy] A control sector giving every sector tagged tag a translucent 3D slab of flat from floor to ceiling, in a holder room of its own at x.
function slabControl(m, x, [floor, ceiling], flat, id, tag) {
  const holder = m.room(x, 3000, x + 256, 3256, { ...ROOM, heightfloor: floor - 16 }, () => ({ side: { texturemiddle: "STARTAN2" } }));
  m.block(x + 64, 3064, x + 192, 3192, { ...ROOM, heightfloor: floor, heightceiling: ceiling, texturefloor: flat, textureceiling: flat, id },
    holder, () => ({ texturebottom: "STARTAN2", texturemiddle: "REDWALL" }), () => ({ texturemiddle: "REDWALL" }),
    (edge) => (edge === "south" ? { special: SPECIAL.Sector_Set3DFloor, arg0: tag, arg1: 1, arg2: 0, arg3: SLAB_ALPHA } : {}));
}

// [Doruk-Aksoy] MAP03: in each pit a thin translucent slab rises past a still translucent slab of another flat and back, so the order they blend in is the one their lifted heights give.
export function buildCrossingSlabsWad() {
  const m = new UdmfMap();
  const room = m.room(0, 0, 1536, 1152, ROOM, () => ({ side: { texturemiddle: "STARTAN2" } }));
  for (let i = 0; i < GRID; i++)
    for (let j = 0; j < GRID; j++) {
      const x = 448 + i * SPACING, y = 128 + j * SPACING;
      m.block(x, y, x + SIZE, y + SIZE, { ...ROOM, heightfloor: -64, id: CROSS_TAG }, room, () => ({}), () => ({ texturebottom: "STARTAN2" }));
    }
  m.block(32, 448, 288, 704, { ...ROOM, heightfloor: movers3d.VANTAGE.z }, room, () => ({ texturebottom: "STARTAN2" }));
  slabControl(m, 3000, MOVER_SLAB, "FLAT14", MOVER_TAG, CROSS_TAG);
  slabControl(m, 3400, STILL_SLAB, "FLAT5_3", 0, CROSS_TAG);
  m.thing({ x: movers3d.VANTAGE.x, y: movers3d.VANTAGE.y, angle: 0, type: 1 });
  const loop = new AcsScript().label("up")
    .emit(...callSpecial(SPECIAL.FloorAndCeiling_RaiseByValue, [MOVER_TAG, 8, MOVER_RISE]), PCD.DELAYDIRECT, MOVER_RISE + 16)
    .emit(...callSpecial(SPECIAL.FloorAndCeiling_LowerByValue, [MOVER_TAG, 8, MOVER_RISE]), PCD.DELAYDIRECT, MOVER_RISE + 16)
    .jump(PCD.GOTO, "up");
  return wad(mapLumps("MAP03", m, { behavior: acs0(loop.words(), [], { open: false, number: START_SCRIPT }) }));
}

// [Doruk-Aksoy] The crossing slabs held still with the mover wholly above the still slab.
export const CROSS_PAUSES = [{ key: "abovestill", name: "above the still slab", holds: (s) => Number.isFinite(s?.floor) && s.floor >= ABOVE_STILL[0] && s.floor <= ABOVE_STILL[1] }];

export function buildManyMoversSlopesPk3() {
  return pk3([
    { name: "maps/MAP01.wad", data: buildSlopesWad() },
    { name: "maps/MAP02.wad", data: movers3d.buildManyMovers3dWad({ name: "MAP02", alpha: SLAB_ALPHA }) },
    { name: "maps/MAP03.wad", data: buildCrossingSlabsWad() },
  ]);
}

// [Doruk-Aksoy] The one frame held still on the slopes: the first platform's centre mid-travel.
export const PAUSES = [{ key: "midtravel", name: "mid-travel", holds: (s) => Number.isFinite(s?.floor) && s.floor >= MID_TRAVEL[0] && s.floor <= MID_TRAVEL[1] }];

export async function judgeLaunch(c, inst, label) {
  // [Doruk-Aksoy] The slopes' walls still bake again as they move, so only their floors are counted.
  if (label.startsWith("MAP01")) return judgeMovers(c, label, { vantage: VANTAGE, sector: SLOPE_SECTOR, pauses: PAUSES, prefix: "manymoversslopes-", walls: false });
  // [Doruk-Aksoy] The still slab is cut again wherever the mover passes through it, so its walls rightly bake again and only floors are counted.
  if (label.startsWith("MAP03")) return judgeMovers(c, label, { vantage: movers3d.VANTAGE, sector: CROSS_SECTOR, pauses: CROSS_PAUSES, prefix: "manymoversslopes-", walls: false, rebuiltCeiling: CROSS_REBUILT_CEILING });
  return judgeMovers(c, label, { vantage: movers3d.VANTAGE, sector: movers3d.CONTROL_SECTOR, pauses: movers3d.PAUSES, prefix: "manymoversslopes-" });
}

runScenarioIfMain(import.meta.url, () => ({ name: "manymoversslopes", wad: buildManyMoversSlopesPk3(), maps: ["MAP01", "MAP02", "MAP03"], sides: [{ name: "vk" }], judgeLaunch }), compareEachLaunch);
