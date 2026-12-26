// [rc4l] A polyobject wall facing the player, UZDoom against ours: exit 0 when Vulkan maps the texture across it as UZDoom does, not one stretched column.
// [Doruk-Aksoy] MAP02's template room is crossed where the node builder must split the door's face, which baked that face out to the split point (ZDCMP2's doors).
// [Doruk-Aksoy] MAP03's template room is lower, shorter and darker than the room the door stands in, whose heights and light UZDoom draws it with (ZDCMP2's doors).
// [Doruk-Aksoy] MAP04's door is two-sided from a higher template, whose texture UZDoom keeps at its own sector's floor (ZDCMP2's dig site gate, which jumped into the sky over its gatehouse).
//
// usage:  node scenarios/polyobjwall.mjs [port]
import { UdmfMap, wad, mapLumps } from "../src/udmf.mjs";
import { runScenarioIfMain } from "../src/template.mjs";
import { SPECIAL, ENGINE_THING } from "../src/doomnums.mjs";

const ROOM = { heightfloor: 0, heightceiling: 256, texturefloor: "FLOOR4_8", textureceiling: "CEIL3_5", lightlevel: 255 };
const LOW_TEMPLATE = { ...ROOM, heightfloor: -64, heightceiling: 64, lightlevel: 96 };
const HIGH_TEMPLATE = { ...ROOM, heightfloor: 64 };

function polyobjWallMap(split, template = ROOM, twoSided = false) {
  const m = new UdmfMap();
  m.room(0, 0, 512, 512, ROOM, () => ({ side: { texturemiddle: "STARTAN2" } }));
  m.thing({ x: 256, y: 128, angle: 90, type: 1 });
  // [rc4l] The polyobject's template, a 128 by 8 box walked counter-clockwise so every face points out, in a room of its own.
  const tpl = m.room(1024, 0, 1280, 256, template, () => ({ side: { texturemiddle: "STARTAN2" } }));
  const side = { texturemiddle: "BIGDOOR1" };
  const box = [[1088, 124], [1216, 124], [1216, 132], [1088, 132]];
  box.forEach(([ax, ay], i) => {
    const [bx, by] = box[(i + 1) % box.length];
    const line = i === 0 ? { special: SPECIAL.Polyobj_StartLine, arg0: 1 } : {};
    if (twoSided) m.opening(ax, ay, bx, by, tpl, tpl, side, side, { ...line, dontpegbottom: true, clipmidtex: true, midtex3d: true });
    else m.wall(ax, ay, bx, by, tpl, side, line);
  });
  // [Doruk-Aksoy] A two-sided line along x 1120 on either side of the template, whose partition cuts its faces in two at their spawn place.
  if (split) {
    m.opening(1120, 0, 1120, 100, tpl, tpl);
    m.opening(1120, 156, 1120, 256, tpl, tpl);
  }
  m.thing({ x: 1152, y: 128, angle: 1, type: ENGINE_THING.PolyAnchor });
  // [rc4l] Moved to the north of the player's room, its south face toward them.
  m.thing({ x: 256, y: 384, angle: 1, type: ENGINE_THING.PolySpawn });
  return m;
}

export function buildPolyobjWallWad() {
  return wad([...mapLumps("MAP01", polyobjWallMap(false)), ...mapLumps("MAP02", polyobjWallMap(true)), ...mapLumps("MAP03", polyobjWallMap(false, LOW_TEMPLATE)),
    ...mapLumps("MAP04", polyobjWallMap(false, HIGH_TEMPLATE, true))]);
}

export const VANTAGES = [{ name: "door", at: { x: 256, y: 128, z: 0, angle: 90, pitch: 0 } }];

// [rc4l] The door's face, where a u stuck at 0 smears one column of BIGDOOR1 into horizontal bands.
export const BOXES = {
  MAP01: { door: { box: [0.35, 0.25, 0.65, 0.75], ceiling: 6 } },
  MAP02: { door: { box: [0.35, 0.25, 0.65, 0.75], ceiling: 6 } },
  // [Doruk-Aksoy] Up to the ceiling, where a door drawn at its template's heights stops at 64 and shows the wall behind it.
  MAP03: { door: { box: [0.35, 0.1, 0.65, 0.75], ceiling: 6 } },
  MAP04: { door: { box: [0.35, 0.1, 0.65, 0.75], ceiling: 6 } },
};

runScenarioIfMain(import.meta.url, () => ({ name: "polyobjwall", wad: buildPolyobjWallWad(), maps: ["MAP01", "MAP02", "MAP03", "MAP04"],
  vantages: VANTAGES, boxes: BOXES }));
