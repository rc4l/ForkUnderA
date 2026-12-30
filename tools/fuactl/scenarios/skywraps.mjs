// [Doruk-Aksoy] Skies whose width does not divide 1024, UZDoom against ours: exit 0 when a 329-wide sky (MAP01, SSNX MAP16's width) and a 2048-wide one (MAP02) go around the dome as often as UZDoom's.
//
// usage:  node scenarios/skywraps.mjs [port]
import { UdmfMap, wad, mapLumps, pk3 } from "../src/udmf.mjs";
import { runScenarioIfMain } from "../src/template.mjs";

export const WIDTHS = { MAP01: 329, MAP02: 2048 };

// [Doruk-Aksoy] A sky w wide of 256-wide pieces, with an imp near one end to show where it stands.
export function skyTexture(name, w) {
  const pieces = Array.from({ length: Math.ceil(w / 256) }, (_, i) => `\tpatch RSKY1, ${i * 256}, 0`);
  return `texture ${name}, ${w}, 128\n{\n${pieces.join("\n")}\n\tpatch TROOA1, 60, 30\n}\n`;
}

const skyName = (map) => `WRAP${WIDTHS[map]}`;

function buildYard() {
  const m = new UdmfMap();
  m.room(0, 0, 768, 768, { heightfloor: 0, heightceiling: 160, texturefloor: "FLOOR4_8", textureceiling: "F_SKY1", lightlevel: 192 },
    () => ({ side: { texturemiddle: "BRICK1" } }));
  m.thing({ x: 384, y: 128, angle: 90, type: 1 });
  return m;
}

export function buildSkyWrapsWad() {
  const maps = Object.keys(WIDTHS);
  return pk3([
    { name: "MAPINFO", data: maps.map((map) => `map ${map} "${map}"\n{\n\tsky1 = "${skyName(map)}", 0\n}\n`).join("\n") },
    { name: "TEXTURES", data: maps.map((map) => skyTexture(skyName(map), WIDTHS[map])).join("\n") },
    ...maps.map((map) => ({ name: `maps/${map}.wad`, data: wad(mapLumps(map, buildYard())) })),
  ]);
}

// [Doruk-Aksoy] Three ways around, since a wrong count agrees wherever the sky starts.
export const VANTAGES = [90, 210, 330].map((angle) => ({ name: `at${angle}`, at: { x: 384, y: 384, z: 0, angle, pitch: -25 } }));

export const BOXES = Object.fromEntries(Object.keys(WIDTHS).map((map) =>
  [map, Object.fromEntries(VANTAGES.map((v) => [v.name, { vantage: v.name, box: [0.02, 0.05, 0.98, 0.4], ceiling: 3 }]))]));

runScenarioIfMain(import.meta.url, () => ({ name: "skywraps", wad: buildSkyWrapsWad(), maps: Object.keys(WIDTHS),
  vantages: VANTAGES, boxes: BOXES, sides: [{ name: "uz", uzdoom: true }, { name: "vk" }] }));
