// [Doruk-Aksoy] Sprites behind, inside and before long translucent walls, UZDoom against ours: exit 0 when each shows through the wall it is behind and over the one it is before, wherever the wall's centre is.
//
// usage:  node scenarios/wallorder.mjs [port]
import { UdmfMap, wad, mapLumps } from "../src/udmf.mjs";
import { runScenarioIfMain } from "../src/template.mjs";
import { SPECIAL } from "../src/doomnums.mjs";

export const POOL_TAG = 9;
// [Doruk-Aksoy] Two still, unlit pillars, a sprite of one frame each.
const PILLARS = [30, 48];
export const ROOM = { heightfloor: 0, heightceiling: 384, texturefloor: "FLOOR4_8", textureceiling: "CEIL3_5", lightlevel: 192 };

export function hall() {
  const m = new UdmfMap();
  const room = m.room(0, 0, 1024, 1024, ROOM, () => ({ side: { texturemiddle: "STARTAN2" } }));
  m.thing({ x: 96, y: 64, angle: 90, type: 1 });
  return { m, room };
}

export const pillars = (m, spots) => spots.forEach(([x, y], i) => m.thing({ x, y, angle: 0, type: PILLARS[i % 2] }));

export function water(m) {
  m.room(2000, 2000, 2064, 2064, { ...ROOM, heightceiling: 352 }, (edge) => ({ side: { texturemiddle: "COMPBLUE" },
    ...(edge === "south" ? { line: { special: SPECIAL.Sector_Set3DFloor, arg0: POOL_TAG, arg1: 2, arg3: 155 } } : {}) }));
}

// [Doruk-Aksoy] SSNX MAP01's fault: a tall, long body of water, a pillar by each end inside it, behind it and before it.
export function longWater() {
  const { m, room } = hall();
  m.block(192, 384, 832, 640, { ...ROOM, id: POOL_TAG }, room);
  water(m);
  pillars(m, [[256, 440], [768, 440], [288, 720], [736, 720], [800, 336], [420, 340]]);
  return m;
}

// [Doruk-Aksoy] The same water on the slant, so no wall of it runs along an axis.
export function slantWater() {
  const { m, room } = hall();
  m.shape([[160, 420], [640, 800], [860, 520], [380, 260]], { ...ROOM, id: POOL_TAG }, room);
  water(m);
  pillars(m, [[270, 420], [700, 640], [340, 700], [780, 760], [560, 290], [820, 440]]);
  return m;
}

// [Doruk-Aksoy] Three half clear panes across the hall, one behind another, with a pillar by an end before each and behind the last.
export function panes(spots = [[920, 260], [140, 340], [940, 460], [180, 560], [900, 660], [260, 760]]) {
  const m = new UdmfMap();
  const ys = [0, 300, 500, 700, 1024];
  const rooms = ys.slice(1).map(() => m.sector(ROOM));
  const side = { texturemiddle: "STARTAN2" };
  rooms.forEach((s, i) => {
    m.wall(0, ys[i], 0, ys[i + 1], s, side);
    m.wall(1024, ys[i + 1], 1024, ys[i], s, side);
    if (i > 0) m.opening(0, ys[i], 1024, ys[i], rooms[i - 1], s, { texturemiddle: "COMPBLUE" }, { texturemiddle: "COMPBLUE" }, { alpha: 0.5, wrapmidtex: true });
  });
  m.wall(1024, 0, 0, 0, rooms[0], side);
  m.wall(0, 1024, 1024, 1024, rooms[3], side);
  m.thing({ x: 96, y: 64, angle: 90, type: 1 });
  pillars(m, spots);
  return m;
}

export const MAPS = ["MAP01", "MAP02", "MAP03"];

export function buildWallOrderWad() {
  return wad([...mapLumps("MAP01", longWater()), ...mapLumps("MAP02", slantWater()), ...mapLumps("MAP03", panes())]);
}

// [Doruk-Aksoy] Close by one end of the walls, where their centres are farther than the pillars behind them, then along them, where the pillars before their far ends are farther than their centres.
export const VANTAGES = [
  { name: "end", at: { x: 230, y: 190, z: 0, angle: 80, pitch: 0 } },
  { name: "along", at: { x: 80, y: 250, z: 0, angle: 20, pitch: 0 } },
  { name: "middle", at: { x: 560, y: 120, z: 0, angle: 90, pitch: 0 } },
];

const VIEW = { view: { box: [0.02, 0.05, 0.98, 0.95], ceiling: 1 } };
export const BOXES = Object.fromEntries(MAPS.map((m) => [m, VIEW]));

runScenarioIfMain(import.meta.url, () => ({ name: "wallorder", wad: buildWallOrderWad(), maps: MAPS, vantages: VANTAGES, boxes: BOXES }));
