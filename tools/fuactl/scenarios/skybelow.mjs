// [Doruk-Aksoy] The sky below the horizon, UZDoom against ours: exit 0 when a sky floor, and a transfer line's sky raised past its texture's foot, show the texture over again where UZDoom does, rather than its last row smeared into stripes.
//
// usage:  node scenarios/skybelow.mjs [port]
import { UdmfMap, wad, mapLumps } from "../src/udmf.mjs";
import { runScenarioIfMain } from "../src/template.mjs";

const STATIC_INIT = 190, INIT_TRANSFERSKY = 255, TRANSFER_TAG = 5;

// [Doruk-Aksoy] How far down the transfer line's side moves its sky, in texels, as Eviternity II MAP26 does.
export const RAISE = 60;

// [Doruk-Aksoy] A sky height for each way RenderDome sizes its dome: tiled under 128, under 200, to 240 and above; MAP05's is see-through, over a second sky.
export const SKIES = { MAP01: 64, MAP02: 128, MAP03: 200, MAP04: 256, MAP05: 128 };

// [Doruk-Aksoy] SKY1's patch over and over down to each height, and an imp on nothing.
const texture = (map) => {
  const patches = map === "MAP05" ? ["\tpatch TROOA1, 40, 30", "\tpatch TROOA1, 170, 60"]
    : Array.from({ length: Math.ceil(SKIES[map] / 128) }, (_, i) => `\tpatch RSKY1, 0, ${i * 128}`);
  return `texture T${map}, 256, ${SKIES[map]}\n{\n${patches.join("\n")}\n}\n`;
};
const mapinfo = (map) => `map ${map} "Sky ${SKIES[map]}"\n{\n\tsky1 = "T${map}", 0\n\tsky2 = "SKY3", 0\n${map === "MAP05" ? "\tdoublesky\n" : ""}}\n`;

// [Doruk-Aksoy] Two rooms with sky for floor and ceiling and low walls far off: the level's sky, and north of it the raised one.
export function buildSkyBelowMap(map) {
  const m = new UdmfMap();
  const sky = { heightfloor: 0, heightceiling: 96, texturefloor: "F_SKY1", textureceiling: "F_SKY1", lightlevel: 192 };
  const a = m.sector({ ...sky }), b = m.sector({ ...sky, id: TRANSFER_TAG });
  const wall = { texturemiddle: "BRICK1" };
  m.wall(0, 0, 0, 2048, a, wall);
  m.wall(0, 2048, 2048, 2048, a, wall);
  m.wall(2048, 2048, 2048, 0, a, wall);
  m.wall(2048, 0, 0, 0, a, { ...wall, texturetop: `T${map}`, offsety: RAISE }, { special: STATIC_INIT, arg0: TRANSFER_TAG, arg1: INIT_TRANSFERSKY });
  m.wall(0, 2304, 0, 4352, b, wall);
  m.wall(0, 4352, 2048, 4352, b, wall);
  m.wall(2048, 4352, 2048, 2304, b, wall);
  m.wall(2048, 2304, 0, 2304, b, wall);
  m.thing({ x: 1024, y: 1024, angle: 90, type: 1 });
  return m;
}

export function buildSkyBelowWad() {
  const maps = Object.keys(SKIES);
  return wad([{ name: "MAPINFO", data: maps.map(mapinfo).join("") }, { name: "TEXTURES", data: maps.map(texture).join("") },
    ...maps.flatMap((map) => mapLumps(map, buildSkyBelowMap(map)))]);
}

// [Doruk-Aksoy] Down past each room's far wall, and up over the raised room's.
export const VANTAGES = [
  { name: "down", at: { x: 1024, y: 1024, z: 0, angle: 90, pitch: 35 } },
  { name: "raiseddown", at: { x: 1024, y: 3328, z: 0, angle: 90, pitch: 35 } },
  { name: "raisedup", at: { x: 1024, y: 3328, z: 0, angle: 60, pitch: -20 } },
];

// [Doruk-Aksoy] Only sky in each: under the walls, and over them.
const boxes = Object.fromEntries(VANTAGES.map(({ name }) => [name, { vantage: name, box: name === "raisedup" ? [0.05, 0.05, 0.95, 0.6] : [0.05, 0.4, 0.95, 0.95], ceiling: 1 }]));
export const BOXES = Object.fromEntries(Object.keys(SKIES).map((map) => [map, boxes]));

runScenarioIfMain(import.meta.url, () => ({ name: "skybelow", wad: buildSkyBelowWad(), maps: Object.keys(SKIES), vantages: VANTAGES, boxes: BOXES }));
