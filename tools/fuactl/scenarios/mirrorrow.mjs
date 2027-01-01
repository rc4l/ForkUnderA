// [Doruk-Aksoy] Mirrors side by side and one behind another, UZDoom against ours: exit 0 when each shows its own reflection, though mirrors apart on screen share a picture (mirrorrooms judges how many they take).
//
// usage:  node scenarios/mirrorrow.mjs [port]
import { UdmfMap, wad, mapLumps, pk3 } from "../src/udmf.mjs";
import { runScenarioIfMain } from "../src/template.mjs";
import { SPECIAL } from "../src/doomnums.mjs";

export const SIZE = 1024, PANELS = 16;
const MIRROR = { special: SPECIAL.Line_Mirror };
const WALLS = ["BRICK1", "COMPBLUE", "WOOD1", "SP_HOT1"];

// [Doruk-Aksoy] A room whose north wall is a row of mirrored panels, every `gap`th left plain, with mirrored pillars standing before it when pillars.
export function buildMirrorRowMap({ gap = 0, pillars = false }) {
  const m = new UdmfMap(), w = SIZE / PANELS;
  const s = m.sector({ heightfloor: 0, heightceiling: 192, texturefloor: "FLOOR4_8", textureceiling: "CEIL3_5", lightlevel: 208 });
  // [Doruk-Aksoy] Every wall in stretches of their own texture, so a texel from the wrong place or mirror shows.
  const stretch = (x, y, x2, y2, i, props = {}) => m.wall(x, y, x2, y2, s, { texturemiddle: WALLS[i % WALLS.length] }, props);
  for (let i = 0; i < 4; i++) stretch(0, i * 256, 0, (i + 1) * 256, i);
  for (let i = 0; i < PANELS; i++) stretch(i * w, SIZE, (i + 1) * w, SIZE, i, gap && i % gap === gap - 1 ? {} : MIRROR);
  for (let i = 0; i < 4; i++) stretch(SIZE, SIZE - i * 256, SIZE, SIZE - (i + 1) * 256, i + 1);
  for (let i = 0; i < 4; i++) stretch(SIZE - i * 256, 0, SIZE - (i + 1) * 256, 0, i + 2);
  // [Doruk-Aksoy] Square pillars, their faces towards the room, the south ones mirrors over part of the row behind.
  if (pillars) for (const [x, y] of [[300, 700], [620, 800]]) {
    const c = [[x, y], [x + 96, y], [x + 96, y + 96], [x, y + 96]];
    c.forEach(([ax, ay], k) => { const [bx, by] = c[(k + 1) % 4]; stretch(ax, ay, bx, by, k, k === 0 ? MIRROR : {}); });
  }
  m.thing({ x: 512, y: 300, angle: 90, type: 1 });
  return m;
}

// [Doruk-Aksoy] Mirrors edge to edge, with plain panels between, and with others before them.
export const CASES = { MAP01: {}, MAP02: { gap: 3 }, MAP03: { gap: 4, pillars: true } };

export function buildMirrorRowWad() {
  return pk3(Object.entries(CASES).map(([map, c]) => ({ name: `maps/${map}.wad`, data: wad(mapLumps(map, buildMirrorRowMap(c))) })));
}

export const VANTAGES = [
  { name: "square", at: { x: 512, y: 480, z: 0, angle: 90, pitch: 0 } },
  { name: "aslant", at: { x: 360, y: 560, z: 0, angle: 50, pitch: 0 } },
];
export const BOXES = Object.fromEntries(Object.keys(CASES).map((map) =>
  [map, Object.fromEntries(VANTAGES.map((v) => [v.name, { box: [0.02, 0.3, 0.98, 0.7], ceiling: 1.5, vantage: v.name }]))]));

runScenarioIfMain(import.meta.url, () => ({ name: "mirrorrow", wad: buildMirrorRowWad(), maps: Object.keys(CASES), vantages: VANTAGES, boxes: BOXES }));
