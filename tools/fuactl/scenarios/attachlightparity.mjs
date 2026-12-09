// [Doruk-Aksoy] A_AttachLightDef and A_AttachLight's lights on a pillar, UZDoom against ours: exit 0 when each station's light falls as UZDoom's does, a replaced
// light shows only its replacement and a removed one nothing.
//
// usage:  node scenarios/attachlightparity.mjs [port]
import { UdmfMap, wad, mapLumps } from "../src/udmf.mjs";
import { runScenarioIfMain } from "../src/template.mjs";
import { THING } from "../src/doomnums.mjs";

const ROW_Y = 448, VIEW_Y = 192, STATION_WIDTH = 512, FIRST_NUM = 15190, LIGHT_Z = 48;
export const DEF_NAME = "ZXATTACHPARITY";
export const GLDEFS = `pointlight ${DEF_NAME}\n{\n  color 1.0 0.2 0.2\n  size 96\n}\n`;

// [Doruk-Aksoy] Each station's attach lines, and which of the pillar and the floor its light changes against no light at all.
export const STATIONS = [
  { name: "def", lines: [`A_AttachLightDef("a", "${DEF_NAME}")`], lit: ["pillar", "floor"] },
  { name: "direct", lines: ['A_AttachLight("a", 0, "40 ff 40", 96, 0)'], lit: ["pillar", "floor"] },
  { name: "replaced", lines: ['A_AttachLight("a", 0, "ff 40 40", 96, 0)', 'A_AttachLight("a", 0, "40 40 ff", 80, 0)'], lit: ["pillar", "floor"] },
  { name: "removed", lines: ['A_AttachLight("a", 0, "ff ff ff", 96, 0)', 'A_RemoveLight("a")'], lit: [] },
  // [Doruk-Aksoy] A spot (flag 64) aimed along the carrier's angle at the pillar, level.
  { name: "spot", lines: ['A_AttachLight("a", 0, "ff ff 80", 160, 0, 64)'], lit: ["pillar"] },
];

// [Doruk-Aksoy] Each station's invisible carrier, a tic to settle, then its lines, or, `plain`, none.
export const carriersDecorate = (plain = false) => STATIONS.map((st, s) => [`actor ZxAttachParity_${st.name} ${FIRST_NUM + s}`, "{", "\t+NOGRAVITY", "\tStates", "\t{",
  "\tSpawn:", "\t\tTNT1 A 1", ...(plain ? [] : st.lines.map((l) => `\t\tTNT1 A 0 ${l}`)), "\t\tTNT1 A -1", "\t\tStop", "\t}", "}", ""].join("\n")).join("");

const stationX = (s) => STATION_WIDTH / 2 + s * STATION_WIDTH;

// [Doruk-Aksoy] A dim room with a tech pillar per station and its carrier just in front of it, facing it.
export function buildAttachParityWad(plain = false) {
  const m = new UdmfMap();
  m.room(0, 0, STATIONS.length * STATION_WIDTH, 768, { heightfloor: 0, heightceiling: 192, texturefloor: "FLOOR4_8",
    textureceiling: "CEIL3_5", lightlevel: 96 }, () => ({ side: { texturemiddle: "STARTAN2" } }));
  STATIONS.forEach((_, s) => {
    m.thing({ x: stationX(s), y: ROW_Y, angle: 270, type: THING.TechPillar });
    m.thing({ x: stationX(s), y: ROW_Y - 64, height: LIGHT_Z, angle: 90, type: FIRST_NUM + s });
  });
  m.thing({ x: stationX(0), y: VIEW_Y, angle: 90, type: 1 });
  return wad([...mapLumps("MAP01", m), { name: "DECORATE", data: carriersDecorate(plain) }, { name: "GLDEFS", data: GLDEFS }]);
}

export const VANTAGES = STATIONS.map((st, s) => ({ name: st.name, at: { x: stationX(s), y: VIEW_Y, z: 0, angle: 90, pitch: 0 } }));

const PILLAR = [0.475, 0.3, 0.525, 0.58];
const FLOOR = [0.35, 0.72, 0.65, 0.9];

// [Doruk-Aksoy] Each station's pillar and floor, ours within `ceiling` of UZDoom; each part a light changes at least `floor` off no light on both sides, so a light ours drops fails, and an unlit station as no light on ours.
function buildBoxes(ceiling) {
  const boxes = {};
  for (const st of STATIONS)
    for (const [part, box] of [["pillar", PILLAR], ["floor", FLOOR]]) {
      boxes[`${st.name}-${part}`] = { box, vantage: st.name, ceiling };
      if (!st.lit.length) boxes[`${st.name}-${part}-dark`] = { box, vantage: st.name, pair: ["vk", "vkplain"], ceiling: 1 };
      if (!st.lit.includes(part)) continue;
      boxes[`${st.name}-${part}-feat`] = { box, vantage: st.name, pair: ["uz", "uzplain"], floor: 1 };
      boxes[`${st.name}-${part}-ours`] = { box, vantage: st.name, pair: ["vk", "vkplain"], floor: 1 };
    }
  return { MAP01: boxes };
}
export const BOXES = buildBoxes(5);

export const SIDES = [
  { name: "uz", uzdoom: true },
  { name: "vk" },
  { name: "uzplain", uzdoom: true, wad: buildAttachParityWad(true) },
  { name: "vkplain", wad: buildAttachParityWad(true) },
];

runScenarioIfMain(import.meta.url, () => ({ name: "attachlightparity", wad: buildAttachParityWad(), maps: ["MAP01"],
  vantages: VANTAGES, boxes: BOXES, sides: SIDES, pinTics: true }));
