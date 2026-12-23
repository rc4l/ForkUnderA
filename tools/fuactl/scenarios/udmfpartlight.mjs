// [Doruk-Aksoy] UDMF per-part wall light (light_top, light_mid, light_bottom and their lightabsolute_ keys, beside the side's light and lightabsolute), UZDoom against ours: exit 0 when every wall part and a 3D floor's face are lit as UZDoom lights them, from the start and after the room's light changes.
//
// usage:  node scenarios/udmfpartlight.mjs [port]
import { UdmfMap, wad, mapLumps } from "../src/udmf.mjs";
import { runScenarioIfMain, uzdoomVsOurs } from "../src/template.mjs";
import { SPECIAL } from "../src/doomnums.mjs";
import { acs0, callSpecial, PCD } from "../src/acs.mjs";
import { wallBox, screenAt } from "./texturetransforms.mjs";

const SEG = 256, DEPTH = 1536, HEIGHT = 256, ROOM_TAG = 1, FF_TAG = 2;
const ROOM = { heightfloor: 0, heightceiling: HEIGHT, texturefloor: "FLOOR4_8", textureceiling: "CEIL3_5", lightlevel: 144, id: ROOM_TAG };
const WALL = "STARTAN2";
const STEP_FLOOR = 64, STEP_CEILING = 192, STEP_Y = [64, 192];

// [Doruk-Aksoy] The north wall's six middles, west to east: relative, beside a side light, absolute, on an absolute side, absolute over a side light, and the other parts' lights leaving the middle alone.
export const MIDS = [
  { light_mid: 48 },
  { light: 16, light_mid: -40 },
  { light_mid: 200, lightabsolute_mid: true },
  { light: 180, lightabsolute: true, light_mid: 40 },
  { light: -32, light_mid: 96, lightabsolute_mid: true },
  { light_top: 96, light_bottom: -96 },
];

// [Doruk-Aksoy] The south steps' uppers and lowers, west to east, the same kinds of values on the other two parts.
export const STEPS = [
  { light_top: 64, light_bottom: -48 },
  { light: 24, light_top: -56, light_bottom: 40 },
  { light_top: 240, lightabsolute_top: true, light_bottom: 48, lightabsolute_bottom: true },
  { light: 192, lightabsolute: true, light_top: -64, light_bottom: 32 },
  { light_mid: 96 },
  { light: 40, light_top: 120, lightabsolute_top: true },
];

// [Doruk-Aksoy] A room of its own east of the first, a 3D floor's block standing in it and its control sector apart; UZDoom lights a 3D floor's face with its wall's upper light.
const FF = { x0: 1792, x1: 2560, y1: 768, block: [2048, 448, 2304, 576], floor: 64, ceiling: 160, keys: { light_top: 80, light_mid: -80 } };

// [Doruk-Aksoy] Both maps alike; MAP02's script 2 brightens the rooms once the level is up, which relights every wall through the sector light table.
export function buildMap() {
  const m = new UdmfMap();
  const room = m.sector(ROOM);
  MIDS.forEach((keys, i) => m.wall(i * SEG, DEPTH, (i + 1) * SEG, DEPTH, room, { texturemiddle: WALL, ...keys }));
  m.wall(SEG * MIDS.length, DEPTH, SEG * MIDS.length, 0, room, { texturemiddle: WALL });
  m.wall(SEG * MIDS.length, 0, 0, 0, room, { texturemiddle: WALL });
  m.wall(0, 0, 0, DEPTH, room, { texturemiddle: WALL });
  const parts = { texturetop: WALL, texturebottom: WALL };
  STEPS.forEach((keys, i) => m.block(i * SEG + 32, STEP_Y[0], (i + 1) * SEG - 32, STEP_Y[1],
    { ...ROOM, heightfloor: STEP_FLOOR, heightceiling: STEP_CEILING }, room, (edge) => (edge === "north" ? { ...parts, ...keys } : parts)));
  const ffRoom = m.room(FF.x0, 0, FF.x1, FF.y1, ROOM, () => ({ side: { texturemiddle: WALL } }));
  const [bx0, by0, bx1, by1] = FF.block;
  m.block(bx0, by0, bx1, by1, { ...ROOM, id: FF_TAG }, ffRoom, (edge) => (edge === "south" ? FF.keys : {}));
  m.room(FF.x1 + 256, 0, FF.x1 + 384, 128, { ...ROOM, id: 0, heightfloor: FF.floor, heightceiling: FF.ceiling },
    (edge) => (edge === "west" ? { side: { texturemiddle: WALL }, line: { special: SPECIAL.Sector_Set3DFloor, arg0: FF_TAG, arg1: 1, arg2: 0, arg3: 255 } }
      : { side: { texturemiddle: WALL } }));
  m.thing({ x: (SEG * MIDS.length) / 2, y: 900, angle: 90, type: 1 });
  return m;
}

const script = (brighten) => acs0(brighten ? [...callSpecial(SPECIAL.Light_ChangeToValue, [ROOM_TAG, 208]), PCD.TERMINATE] : [PCD.TERMINATE],
  [], { open: false, number: 2 });

export function buildUdmfPartLightWad() {
  return wad([...mapLumps("MAP01", buildMap(), { behavior: script(false) }), ...mapLumps("MAP02", buildMap(), { behavior: script(true) })]);
}

const MIDS_AT = { x: (SEG * MIDS.length) / 2, y: 900 }, STEPS_AT = { x: (SEG * MIDS.length) / 2, y: 860 };
const FF_AT = { x: (FF.block[0] + FF.block[2]) / 2, y: 192 };

export const VANTAGES = [
  { name: "mids", at: { ...MIDS_AT, z: 0, angle: 90, pitch: 0 } },
  { name: "steps", at: { ...STEPS_AT, z: 0, angle: 270, pitch: 0 } },
  { name: "ff", at: { ...FF_AT, z: 0, angle: 90, pitch: 0 } },
];

// [Doruk-Aksoy] The 3D floor's face square on, pulled in like wallBox's.
const EYE = 41;
function ffBox() {
  const depth = FF.block[1] - FF_AT.y, half = (FF.block[2] - FF.block[0]) / 2;
  const [u0, v0] = screenAt(-half, FF.ceiling - EYE, depth), [u1, v1] = screenAt(half, FF.floor - EYE, depth);
  const padU = (u1 - u0) * 0.08, padV = (v1 - v0) * 0.12;
  return [u0 + padU, v0 + padV, u1 - padU, v1 - padV].map((f) => Math.round(f * 1000) / 1000);
}

const CEILING = 1, BLOCK = 4;
const judged = (vantage, box) => ({ vantage, box, ceiling: CEILING, block: BLOCK });

function mapBoxes() {
  return {
    ...Object.fromEntries(MIDS.map((_, i) => [`mid${i}`, judged("mids", wallBox(i * SEG, (i + 1) * SEG, 0, HEIGHT, DEPTH - MIDS_AT.y))])),
    ...Object.fromEntries(STEPS.flatMap((_, i) => {
      const x0 = i * SEG + 32, x1 = (i + 1) * SEG - 32, depth = STEPS_AT.y - STEP_Y[1];
      return [[`top${i}`, judged("steps", wallBox(x0, x1, STEP_CEILING, HEIGHT, depth, true))],
        [`bottom${i}`, judged("steps", wallBox(x0, x1, 0, STEP_FLOOR, depth, true))]];
    })),
    // [Doruk-Aksoy] Per 16-pixel blocks: the face's texture sits a fraction of a texel off UZDoom's (1.1 per 4 pixels, 0.38 per 16), and a wrong light reads 24 or more either way.
    ff: { ...judged("ff", ffBox()), block: 16 },
  };
}

export const BOXES = { MAP01: mapBoxes(), MAP02: mapBoxes() };

export const SIDES = uzdoomVsOurs({ commands: ["puke 2"] });

runScenarioIfMain(import.meta.url, () => ({ name: "udmfpartlight", wad: buildUdmfPartLightWad(), maps: ["MAP01", "MAP02"],
  vantages: VANTAGES, boxes: BOXES, sides: SIDES }));
