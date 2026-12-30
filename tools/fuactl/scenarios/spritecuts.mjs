// [Doruk-Aksoy] Sprites standing across translucent walls, UZDoom against ours: exit 0 when each is cut where the wall meets it, its far part showing through the wall and its near part over it.
//
// usage:  node scenarios/spritecuts.mjs [port]
import { UdmfMap, wad, mapLumps } from "../src/udmf.mjs";
import { runScenarioIfMain } from "../src/template.mjs";
import { hall, water, pillars, panes, POOL_TAG, ROOM } from "./wallorder.mjs";

// [Doruk-Aksoy] A pool with a pillar in the line of each side, one at a corner two sides meet at, and one with its middle a little off the line.
export function pool() {
  const { m, room } = hall();
  m.block(320, 384, 704, 704, { ...ROOM, id: POOL_TAG }, room);
  water(m);
  pillars(m, [[400, 384], [620, 384], [320, 540], [704, 560], [512, 704], [500, 390], [704, 384]]);
  return m;
}

// [Doruk-Aksoy] Water on the slant with pillars in the lines of its two near sides.
export function slant() {
  const { m, room } = hall();
  m.shape([[160, 420], [640, 800], [860, 520], [380, 260]], { ...ROOM, id: POOL_TAG }, room);
  water(m);
  pillars(m, [[270, 340], [500, 325], [740, 455], [750, 660], [400, 610]]);
  return m;
}

// [Doruk-Aksoy] Half clear panes with pillars in their lines, near and far.
export const paned = () => panes([[300, 300], [620, 304], [860, 300], [200, 500], [700, 496], [420, 700], [900, 700]]);

export const LAYERS = 16;

// [Doruk-Aksoy] A fading portal as Eviternity builds them, sixteen faint panes two units apart, with what may be passing through standing in it: a pillar, a half clear one and an additive one, and one more behind it all.
export function portal() {
  const m = new UdmfMap(), deep = 2, front = 440;
  const ys = [0, ...Array.from({ length: LAYERS }, (_, i) => front + i * deep), 1024], side = { texturemiddle: "STARTAN2" }, pane = { texturemiddle: "COMPBLUE" };
  const rooms = ys.slice(1).map(() => m.sector(ROOM));
  rooms.forEach((s, i) => {
    m.wall(0, ys[i], 0, ys[i + 1], s, side);
    m.wall(1024, ys[i + 1], 1024, ys[i], s, side);
    if (i > 0) m.opening(0, ys[i], 1024, ys[i], rooms[i - 1], s, pane, pane, { alpha: 0.08, wrapmidtex: true });
  });
  m.wall(1024, 0, 0, 0, rooms[0], side);
  m.wall(0, 1024, 1024, 1024, rooms[LAYERS], side);
  m.thing({ x: 96, y: 64, angle: 90, type: 1 });
  const middle = front + LAYERS * deep / 2 + 1;
  pillars(m, [[320, middle]]);
  m.thing({ x: 500, y: middle, angle: 0, type: 48, renderstyle: "translucent", alpha: 0.5 });
  m.thing({ x: 700, y: middle, angle: 0, type: 30, renderstyle: "add", alpha: 0.75 });
  pillars(m, [[600, 620]]);
  return m;
}

export const MAPS = ["MAP01", "MAP02", "MAP03", "MAP04"];

export function buildSpriteCutsWad() {
  return wad([...mapLumps("MAP01", pool()), ...mapLumps("MAP02", slant()), ...mapLumps("MAP03", paned()), ...mapLumps("MAP04", portal())]);
}

// [Doruk-Aksoy] Each at an angle to every wall, since a sprite facing the view stands flat in a wall seen square on.
export const VANTAGES = [
  { name: "left", at: { x: 130, y: 130, z: 0, angle: 50, pitch: 0 } },
  { name: "right", at: { x: 900, y: 120, z: 0, angle: 125, pitch: 0 } },
  { name: "low", at: { x: 560, y: 100, z: 0, angle: 70, pitch: 0 } },
  { name: "near", at: { x: 440, y: 150, z: 0, angle: 75, pitch: 0 } },
  { name: "close", at: { x: 760, y: 190, z: 0, angle: 120, pitch: 0 } },
];

const VIEW = { view: { box: [0.02, 0.05, 0.98, 0.95], ceiling: 1 } };
// [Doruk-Aksoy] The part of a sprite that only cutting draws right, as each view shows it, since the whole view's mean hides a few sprites: within 2.5 of UZDoom cut and 9 or more off it whole, or in the faint portal 0.7 and 2.
export const CUTS = {
  MAP01: { left: [0.544, 0.467, 0.563, 0.589], right: [0.563, 0.356, 0.575, 0.567], low: [0.431, 0.256, 0.450, 0.611], near: [0.325, 0.456, 0.356, 0.656], close: [0.588, 0.444, 0.625, 0.667] },
  MAP02: { left: [0.456, 0.456, 0.487, 0.633], right: [0.563, 0.467, 0.581, 0.589], low: [0.212, 0.133, 0.237, 0.678], near: [0.500, 0.122, 0.531, 0.678], close: [0.256, 0.211, 0.281, 0.633] },
  MAP03: { left: [0.531, 0.456, 0.563, 0.633], right: [0.650, 0.444, 0.694, 0.700], low: [0.775, 0.467, 0.800, 0.611], close: [0.100, 0.467, 0.125, 0.600] },
  MAP04: { left: [0.438, 0.467, 0.456, 0.589], right: [0.512, 0.478, 0.525, 0.578], close: [0.594, 0.467, 0.613, 0.622] },
};
export const CUT_CEILING = { MAP01: 4, MAP02: 4, MAP03: 4, MAP04: 1.4 };
export const BOXES = Object.fromEntries(MAPS.map((m) => [m, { ...VIEW,
  ...Object.fromEntries(Object.entries(CUTS[m]).map(([vantage, box]) => [`${vantage}cut`, { box, block: 8, ceiling: CUT_CEILING[m], vantage }])) }]));

runScenarioIfMain(import.meta.url, () => ({ name: "spritecuts", wad: buildSpriteCutsWad(), maps: MAPS, vantages: VANTAGES, boxes: BOXES }));
