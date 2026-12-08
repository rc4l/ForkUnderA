// [Doruk-Aksoy] UZDoom's light class flags from DECORATE (+DYNAMICLIGHT.SUBTRACTIVE, DONTLIGHTACTORS, DONTLIGHTOTHERS and the rest), UZDoom against ours: exit 0 when each station's light falls as UZDoom's does.
//
// usage:  node scenarios/lightflags.mjs [port]
import { UdmfMap, wad, mapLumps } from "../src/udmf.mjs";
import { runScenarioIfMain } from "../src/template.mjs";
import { THING } from "../src/doomnums.mjs";

const ROW_Y = 448, VIEW_Y = 192, STATION_WIDTH = 512, FIRST_NUM = 15160;

// [Doruk-Aksoy] Each station's light flags, and which of the floor and the pillar its flags change against the unflagged light.
export const STATIONS = [
  { name: "sub", flags: ["SUBTRACTIVE"], floorDiffers: true, pillarDiffers: true },
  { name: "actors", flags: ["DONTLIGHTACTORS"], pillarDiffers: true },
  { name: "others", flags: ["DONTLIGHTOTHERS"], pillarDiffers: true },
  // [Doruk-Aksoy] Flags that change nothing a light placed on its own shows, read so a UZDoom light class loads.
  { name: "rest", flags: ["ADDITIVE", "DONTLIGHTSELF", "NOSHADOWMAP", "DONTLIGHTMAP"] },
];

// [Doruk-Aksoy] Each station's light class, a red point light with its flags, or, `plain`, without them.
export const lightsDecorate = (plain = false) => STATIONS.map((st, s) =>
  `actor ZxLightFlags_${st.name} : PointLight ${FIRST_NUM + s}\n{\n${plain ? "" : st.flags.map((f) => `  +DYNAMICLIGHT.${f}\n`).join("")}}\n`).join("");

const stationX = (s) => STATION_WIDTH / 2 + s * STATION_WIDTH;

// [Doruk-Aksoy] A dim room with a tech pillar per station and its light just in front of it, lighting the pillar and the floor before it.
export function buildLightFlagsWad(plain = false) {
  const m = new UdmfMap();
  m.room(0, 0, STATIONS.length * STATION_WIDTH, 768, { heightfloor: 0, heightceiling: 192, texturefloor: "FLOOR4_8",
    textureceiling: "CEIL3_5", lightlevel: 96 }, () => ({ side: { texturemiddle: "STARTAN2" } }));
  STATIONS.forEach((st, s) => {
    m.thing({ x: stationX(s), y: ROW_Y, angle: 270, type: THING.TechPillar });
    m.thing({ x: stationX(s), y: ROW_Y - 48, height: 48, type: FIRST_NUM + s, arg0: 255, arg1: 64, arg2: 64, arg3: 128 });
  });
  m.thing({ x: stationX(0), y: VIEW_Y, angle: 90, type: 1 });
  return wad([...mapLumps("MAP01", m), { name: "DECORATE", data: lightsDecorate(plain) }]);
}

export const VANTAGES = STATIONS.map((st, s) => ({ name: st.name, at: { x: stationX(s), y: VIEW_Y, z: 0, angle: 90, pitch: 0 } }));

const PILLAR = [0.475, 0.3, 0.525, 0.58];
const FLOOR = [0.35, 0.72, 0.65, 0.9];

// [Doruk-Aksoy] Each station's pillar and floor, ours within `ceiling` of UZDoom, and each one its flags change at least `floor` off the unflagged light on both sides, so a flag ours drops fails.
function buildBoxes(ceiling) {
  const boxes = {};
  for (const st of STATIONS)
    for (const [part, box, differs] of [["pillar", PILLAR, st.pillarDiffers], ["floor", FLOOR, st.floorDiffers]]) {
      boxes[`${st.name}-${part}`] = { box, vantage: st.name, ceiling };
      if (!differs) continue;
      boxes[`${st.name}-${part}-feat`] = { box, vantage: st.name, pair: ["uz", "uzplain"], floor: 1 };
      boxes[`${st.name}-${part}-ours`] = { box, vantage: st.name, pair: ["vk", "vkplain"], floor: 1 };
    }
  return { MAP01: boxes };
}
export const BOXES = buildBoxes(5);

export const SIDES = [
  { name: "uz", uzdoom: true },
  { name: "vk" },
  { name: "uzplain", uzdoom: true, wad: buildLightFlagsWad(true) },
  { name: "vkplain", wad: buildLightFlagsWad(true) },
];

runScenarioIfMain(import.meta.url, () => ({ name: "lightflags", wad: buildLightFlagsWad(), maps: ["MAP01"],
  vantages: VANTAGES, boxes: BOXES, sides: SIDES, pinTics: true }));
