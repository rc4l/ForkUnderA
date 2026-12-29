// [Doruk-Aksoy] A 3D floor's sides seen from inside it, UZDoom against ours: exit 0 when an eye standing in water sees the walls of it as UZDoom draws them, and none for a slab that has no inward sides.
//
// usage:  node scenarios/waterinside.mjs [port]
import { UdmfMap, wad, mapLumps } from "../src/udmf.mjs";
import { acs0, callSpecial, PCD } from "../src/acs.mjs";
import { runScenarioIfMain } from "../src/template.mjs";
import { SPECIAL } from "../src/doomnums.mjs";

const POOL_TAG = 9, CONTROL_TAG = 5, LEDGE_TAG = 7;

// [Doruk-Aksoy] Sector_Set3DFloor's types: water, a slab walked through, and the same drawn inside too.
export const TYPE = { water: 2, open: 3, openInside: 3 + 4 };

// [Doruk-Aksoy] The slab's control room off to the side, its floor and ceiling the slab's bottom and top.
function control(m, x, low, high, tag, type, alpha, id) {
  m.room(x, 2000, x + 64, 2064, { heightfloor: low, heightceiling: high, texturefloor: "FLAT14", textureceiling: "FLAT14", lightlevel: 192, id },
    (edge) => ({ side: { texturemiddle: "COMPBLUE" }, ...(edge === "south" ? { line: { special: SPECIAL.Sector_Set3DFloor, arg0: tag, arg1: type, arg3: alpha } } : {}) }));
}

// [Doruk-Aksoy] SSNX MAP01's waterfall: a slab from the floor up filling a square in the middle of a room, with a solid ledge all round it when `ledge`.
export function waterfall(type, alpha, { ledge = false, low = 0 } = {}) {
  const m = new UdmfMap();
  const plain = { heightfloor: 0, heightceiling: 256, texturefloor: "FLOOR4_8", textureceiling: "CEIL3_5", lightlevel: 192 };
  const room = m.room(0, 0, 1024, 1024, { ...plain, ...(ledge ? { id: LEDGE_TAG } : {}) }, () => ({ side: { texturemiddle: "STARTAN2" } }));
  m.block(352, 384, 672, 640, { ...plain, id: POOL_TAG }, room);
  control(m, 2000, low, 128, POOL_TAG, type, alpha, CONTROL_TAG);
  if (ledge) control(m, 2200, 72, 96, LEDGE_TAG, 1, 255, 0);
  m.thing({ x: 512, y: 512, angle: 90, type: 1 });
  return m;
}

// [Doruk-Aksoy] A second in, once the level is baked, one of the slab's planes moves a unit a tic, so its faces are lifted.
const move = (special, units) => ({ behavior: acs0([PCD.DELAYDIRECT, 35, ...callSpecial(special, [CONTROL_TAG, 8, units]), PCD.TERMINATE]) });

// [Doruk-Aksoy] MAP01 water, MAP02 a slab with no inward sides, MAP03 one with them and opaque, MAP04 water that rises, MAP05 water whose inward faces fill the gaps over and under a ledge outside it.
// [Doruk-Aksoy] MAP06 an opaque slab whose bottom sinks to the floor, which hides it, and MAP07 one whose bottom rises off the floor, which shows it.
export function buildWaterInsideWad() {
  return wad([
    ...mapLumps("MAP01", waterfall(TYPE.water, 155)),
    ...mapLumps("MAP02", waterfall(TYPE.open, 155)),
    ...mapLumps("MAP03", waterfall(TYPE.openInside, 255)),
    ...mapLumps("MAP04", waterfall(TYPE.water, 155), move(SPECIAL.Ceiling_RaiseByValue, 48)),
    ...mapLumps("MAP05", waterfall(TYPE.water, 155, { ledge: true })),
    ...mapLumps("MAP06", waterfall(TYPE.openInside, 255, { low: 24 }), move(SPECIAL.Floor_LowerByValue, 24)),
    ...mapLumps("MAP07", waterfall(TYPE.openInside, 255), move(SPECIAL.Floor_RaiseByValue, 24)),
  ]);
}

export const MAPS = ["MAP01", "MAP02", "MAP03", "MAP04", "MAP05", "MAP06", "MAP07"];

// [Doruk-Aksoy] Into a corner from inside, square on to one side, and from outside, where the near side and the far side's inward face both show.
export const VANTAGES = [
  { name: "corner", at: { x: 560, y: 560, z: 0, angle: 215, pitch: 0 } },
  { name: "square", at: { x: 512, y: 420, z: 0, angle: 90, pitch: 0 } },
  { name: "outside", at: { x: 420, y: 160, z: 0, angle: 75, pitch: 0 } },
];

const VIEW = { view: { box: [0.02, 0.05, 0.98, 0.95], ceiling: 1 } };
export const BOXES = Object.fromEntries(MAPS.map((m) => [m, VIEW]));

runScenarioIfMain(import.meta.url, () => ({ name: "waterinside", wad: buildWaterInsideWad(), maps: MAPS, vantages: VANTAGES, boxes: BOXES }));
