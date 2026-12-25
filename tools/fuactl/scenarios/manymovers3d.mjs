// [Doruk-Aksoy] A grid of pits under 3D slabs whose bottoms rise and fall without end: exit 0 when the slabs' faces and the pits' light bands are lifted by the level's vertex shader rather than baked again each frame, as ZDCMP2's boss arena re-baked every wall its moving 3D floors touch, and a frame paused mid-move, lifted and then settled, matches the same frame after fua_mesh_rebuild bakes everything where it stands.
//
// usage:  node scenarios/manymovers3d.mjs [port]
import { UdmfMap, wad, mapLumps } from "../src/udmf.mjs";
import { runScenarioIfMain, compareEachLaunch } from "../src/template.mjs";
import { SPECIAL } from "../src/doomnums.mjs";
import { acs0, callSpecial, PCD } from "../src/acs.mjs";
import { judgeMovers } from "./manymovers.mjs";

const ROOM = { heightfloor: 0, heightceiling: 384, texturefloor: "FLOOR4_8", textureceiling: "CEIL3_5", lightlevel: 192 };
export const PIT_TAG = 6, SLAB_TAG = 7, GRID = 4, START_SCRIPT = 2;
// [Doruk-Aksoy] Sector_Set3DFloor's solid type.
const SOLID = 1;
// [Doruk-Aksoy] The slab's top, and the floors its control sector travels between, so its bottom passes the room's floor each trip.
export const SLAB_TOP = 160, SLAB_LOW = -48, SLAB_HIGH = 40;
// [Doruk-Aksoy] The slab's control sector, after the room's, the pits' and the ledge's, its holder's coming first.
export const CONTROL_SECTOR = GRID * GRID + 3;
// [Doruk-Aksoy] The bottoms at which the slab is well away from where it was baked and from the room's floor.
export const MID_TRAVEL = [12, 30];
// [Doruk-Aksoy] Standing on a ledge above the slabs, so their tops, faces and the pits under them are in view.
export const VANTAGE = { x: 272, y: 576, z: 224, angle: 0, pitch: 18 };

// [Doruk-Aksoy] A room with GRID x GRID pits tagged PIT_TAG, a 3D slab of alpha in each from one control sector which closed script 2 sets rising and falling, a darker light under the slab, every other column's pit sides pegged, and a ledge west of them for the player, as map name.
export function buildManyMovers3dWad({ name = "MAP01", alpha = 255 } = {}) {
  const m = new UdmfMap();
  const room = m.room(0, 0, 1536, 1152, ROOM, () => ({ side: { texturemiddle: "STARTAN2" } }));
  for (let i = 0; i < GRID; i++)
    for (let j = 0; j < GRID; j++) {
      const x = 448 + i * 256, y = 128 + j * 256;
      m.block(x, y, x + 128, y + 128, { ...ROOM, heightfloor: -64, texturefloor: "FLAT14", id: PIT_TAG }, room,
        () => ({}), () => ({ texturebottom: "STARTAN2" }), () => (i % 2 ? { dontpegbottom: true } : {}));
    }
  m.block(32, 448, 288, 704, { ...ROOM, heightfloor: VANTAGE.z }, room, () => ({ texturebottom: "STARTAN2" }));
  const holder = m.room(3000, 3000, 3256, 3256, { ...ROOM, heightfloor: SLAB_LOW, lightlevel: 96 }, () => ({ side: { texturemiddle: "STARTAN2" } }));
  m.block(3064, 3064, 3192, 3192, { ...ROOM, heightfloor: SLAB_HIGH, heightceiling: SLAB_TOP, texturefloor: "FLAT1", textureceiling: "FLAT1", lightlevel: 96, id: SLAB_TAG },
    holder, () => ({ texturebottom: "STARTAN2", texturemiddle: "REDWALL" }), () => ({ texturemiddle: "REDWALL" }),
    (edge) => (edge === "south" ? { special: SPECIAL.Sector_Set3DFloor, arg0: PIT_TAG, arg1: SOLID, arg2: 0, arg3: alpha } : {}));
  m.thing({ x: VANTAGE.x, y: VANTAGE.y, angle: 0, type: 1 });
  const start = [...callSpecial(SPECIAL.Plat_PerpetualRaise, [SLAB_TAG, 8, 4]), PCD.TERMINATE];
  return wad(mapLumps(name, m, { behavior: acs0(start, [], { open: false, number: START_SCRIPT }) }));
}

// [Doruk-Aksoy] Whether the slab's bottom is mid-travel, so a lifted frame shows faces and bands away from where they were baked.
export function midTravel(floor) {
  return Number.isFinite(floor) && floor >= MID_TRAVEL[0] && floor <= MID_TRAVEL[1];
}

// [Doruk-Aksoy] The one frame held still: the slab's bottom mid-travel.
export const PAUSES = [{ key: "midtravel", name: "mid-travel", holds: (s) => midTravel(s?.floor) }];

export async function judgeLaunch(c, inst, label) {
  return judgeMovers(c, label, { vantage: VANTAGE, sector: CONTROL_SECTOR, pauses: PAUSES, prefix: "manymovers3d-" });
}

runScenarioIfMain(import.meta.url, () => ({ name: "manymovers3d", wad: buildManyMovers3dWad(), maps: ["MAP01"], sides: [{ name: "vk" }], judgeLaunch }), compareEachLaunch);
