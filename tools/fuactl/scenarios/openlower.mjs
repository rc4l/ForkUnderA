// [Doruk-Aksoy] A raised sill whose untextured lower rises above the eye, UZDoom against ours: exit 0 when the gap is left open onto the room beyond, as Legacy of Rust MAP06's windows are.
//
// usage:  node scenarios/openlower.mjs [port]
import { UdmfMap, wad, mapLumps } from "../src/udmf.mjs";
import { runScenarioIfMain } from "../src/template.mjs";

const LIGHT = 160, SILL = 96;

// [Doruk-Aksoy] A hall crossed by a thin sill at SILL, its faces left without a lower texture, and a red wall beyond it.
export function buildOpenLowerWad() {
  const m = new UdmfMap();
  const room = m.room(0, 0, 1024, 2048, { heightfloor: 0, heightceiling: 256, texturefloor: "FLOOR4_8", textureceiling: "CEIL3_5",
    lightlevel: LIGHT }, (edge) => ({ side: { texturemiddle: edge === "north" ? "REDWALL" : "STARTAN2" } }));
  m.block(128, 1000, 896, 1032, { heightfloor: SILL, heightceiling: 256, texturefloor: "FLAT14", textureceiling: "CEIL3_5",
    lightlevel: LIGHT }, room);
  m.thing({ x: 512, y: 600, angle: 90, type: 1 });
  return wad(mapLumps("MAP01", m));
}

// [Doruk-Aksoy] Standing on the hall's floor, below the sill's top, facing it.
export const VANTAGES = [{ name: "sill", at: { x: 512, y: 600, z: 0, angle: 90, pitch: 0 } }];

// [Doruk-Aksoy] The sill's face around eye height, where the old flood drew the sill's floor as a wall.
export const BOXES = { MAP01: { gap: { box: [0.2, 0.44, 0.8, 0.56], ceiling: 3, vantage: "sill" } } };

runScenarioIfMain(import.meta.url, () => ({ name: "openlower", wad: buildOpenLowerWad(), maps: ["MAP01"],
  vantages: VANTAGES, boxes: BOXES }));
