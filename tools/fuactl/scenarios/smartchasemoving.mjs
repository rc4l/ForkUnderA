// [Doruk-Aksoy] Six lanes of +FUA_SMARTCHASE walkers off the player's room whose only way out is made by 3D floors, polyobjects or a lift, or taken away by them: once all are woken by sound, each lane's walkers not in the room at the end are held under a ceiling (features/smart-chase).
//
// usage:  node scenarios/smartchasemoving.mjs [port]
import { UdmfMap, wad, mapLumps } from "../src/udmf.mjs";
import { acsScripts, callSpecial, ACSF, PCD } from "../src/acs.mjs";
import { ENGINE_THING, SPECIAL } from "../src/doomnums.mjs";
import { runScenarioIfMain, compareCounter, MUTE } from "../src/template.mjs";
import { decorate } from "./smartchase.mjs";

export const ROOM = 1024, LANE_LENGTH = 1600, LANE_WIDTH = 704, SPACE = 768, ROOM_TAG = 9, RUN_SCRIPT = 1;
const PIT = -160, KINDS = [20, 30], PER_KIND = 4, RISE_AFTER = 12 * 35;
// [Doruk-Aksoy] Soon enough that the plain chase, which stumbles out of most lanes in the end, still has walkers in each.
export const COUNT_AFTER_TICS = 50 * 35;
const WALL = { texturemiddle: "STARTAN2" };
const FLOOR = { heightfloor: 0, heightceiling: 256, texturefloor: "FLOOR4_8", textureceiling: "CEIL3_5", lightlevel: 192 };

// [Doruk-Aksoy] Rows and columns are measured from the room's edge and the lane's south side; at(x, y) names a tile's sector by its middle, "floor" being the room's height and null solid.
// [Doruk-Aksoy] slabs are 3D floors over the sector of that name, polys blocks standing at `at` from the lane's corner, and start the specials the lane runs, `late` those after RISE_AFTER.
const pitWithBridges = (names) => ({ xs: [0, 500, 900, LANE_LENGTH], ys: [0, 288, 416, 560, 688, LANE_WIDTH], at: (x, y) => (x < 500 || x > 900 ? "floor" : (y > 288 && y < 416 && names[0]) || (y > 560 && y < 688 && names[1]) || "pit"),
  sectors: { pit: { heightfloor: PIT }, ...Object.fromEntries(names.filter(Boolean).map((n) => [n, { heightfloor: PIT }])) } });
const wallWithGaps = { xs: [0, 700, 716, LANE_LENGTH], ys: [0, 288, 416, 560, 688, LANE_WIDTH], at: (x, y) => (x < 700 || x > 716 || (y > 288 && y < 416) || (y > 560 && y < 688) ? "floor" : null), sectors: {} };
const DEFS = [
  { name: "bridge", ...pitWithBridges([null, "far"]), slabs: { far: [-16, 0] }, left: 0 },
  { name: "under", xs: [0, 500, 900, LANE_LENGTH], ys: [0, 560, 688, LANE_WIDTH], at: (x, y) => (x < 500 || x > 900 ? "floor" : y > 560 && y < 688 ? "high" : "low"),
    sectors: { high: {}, low: {} }, slabs: { high: [96, 112], low: [40, 112] }, left: 0 },
  { name: "falls", ...pitWithBridges(["near", "far"]), slabs: { near: [-16, 0], far: [-16, 0] }, start: (tag) => [[SPECIAL.FloorAndCeiling_LowerByValue, tag("near"), 64, 144]], left: 0 },
  { name: "rises", ...pitWithBridges([null, "far"]), slabs: { far: [PIT, PIT + 16] }, late: (tag) => [[SPECIAL.FloorAndCeiling_RaiseByValue, tag("far"), 32, -PIT - 16]], left: 1 },
  { name: "polys", ...wallWithGaps, polys: [{ at: [708, 488] }, { at: [708, 624] }], start: (tag, poly) => [[SPECIAL.Polyobj_Move, poly(0), 64, 192, 136]],
    late: (tag, poly) => [[SPECIAL.Polyobj_Move, poly(1), 32, 0, 160]], left: 1 },
  { name: "lift", xs: [0, 700, 828, LANE_LENGTH], ys: [0, 500, 628, LANE_WIDTH], at: (x, y) => (x < 700 ? "floor" : x < 828 && y > 500 && y < 628 ? "lift" : "down"),
    sectors: { down: { heightfloor: -128 }, lift: { heightfloor: -128 } }, start: (tag) => [[SPECIAL.Plat_PerpetualRaise, tag("lift"), 32, 35]], left: 2 },
];
// [Doruk-Aksoy] A lane south of the player is turned over, so its way out lies away from the player and the plain chase presses past it; a script's slide north or south turns with it.
export const LANES = DEFS.map((lane, k) => (k >= DEFS.length / 2 ? lane : { ...lane, ys: lane.ys.map((y) => LANE_WIDTH - y).reverse(), at: (x, y) => lane.at(x, LANE_WIDTH - y),
  polys: lane.polys?.map((p) => ({ at: [p.at[0], LANE_WIDTH - p.at[1]] })) }));
export const tidOf = (lane, kind, i) => 1000 * (lane + 1) + kind * 10 + i;
export const cvarOf = (lane) => `zx_moving_${lane.name}`;
export const tagOf = (lane, name) => 100 * (lane + 1) + Object.keys(LANES[lane].sectors).indexOf(name);
// [Doruk-Aksoy] The sector a special moves: a slab's model, else the sector itself.
export const moverOf = (lane, name) => tagOf(lane, name) + (LANES[lane].slabs?.[name] ? 50 : 0);
export const polyOf = (lane, i) => 10 * (lane + 1) + i;

export function buildMovingMap() {
  const m = new UdmfMap(), H = SPACE * LANES.length, R = m.sector({ ...FLOOR, id: ROOM_TAG });
  m.wall(0, 0, 0, H, R, WALL); m.wall(0, H, ROOM, H, R, WALL); m.wall(ROOM, 0, 0, 0, R, WALL);
  let away = 0;
  for (let k = 0; k < LANES.length; k++) {
    const lane = LANES[k], y0 = SPACE * k + (SPACE - LANE_WIDTH) / 2, all = { floor: m.sector(FLOOR) };
    for (const [name, props] of Object.entries(lane.sectors)) all[name] = m.sector({ ...FLOOR, ...props, id: tagOf(k, name) });
    // [Doruk-Aksoy] The room's east wall below the lane, and past the last one to the corner.
    m.wall(ROOM, y0, ROOM, SPACE * k - (k ? (SPACE - LANE_WIDTH) / 2 : 0), R, WALL);
    if (k === LANES.length - 1) m.wall(ROOM, H, ROOM, y0 + LANE_WIDTH, R, WALL);
    const { xs, ys } = lane, sectorAt = (i, j) => { const n = lane.at((xs[i] + xs[i + 1]) / 2, (ys[j] + ys[j + 1]) / 2); return n === null ? null : all[n]; };
    m.tiles(xs.map((x) => ROOM + x), ys.map((y) => y0 + y), sectorAt, WALL, (i) => (i < 0 ? R : null));
    const model = (sector, line) => { const x = 4096 + 256 * away++; m.room(x, 0, x + 128, 128, sector, (edge) => ({ side: WALL, line: edge === "west" ? line : {} })); return x; };
    for (const [name, [bottom, top]] of Object.entries(lane.slabs || {}))
      model({ ...FLOOR, heightfloor: bottom, heightceiling: top, id: moverOf(k, name) }, { special: SPECIAL.Sector_Set3DFloor, arg0: tagOf(k, name), arg1: 1, arg2: 0, arg3: 255 });
    (lane.polys || []).forEach((poly, i) => {
      const x = 4096 + 256 * away++, tpl = m.room(x, 0, x + 192, 192, FLOOR, () => ({ side: WALL })), side = { texturemiddle: "BIGDOOR2" }, w = 8, h = 68, cx = x + 96, cy = 96;
      m.wall(cx - w, cy - h, cx + w, cy - h, tpl, side, { special: SPECIAL.Polyobj_StartLine, arg0: polyOf(k, i) });
      m.wall(cx + w, cy - h, cx + w, cy + h, tpl, side); m.wall(cx + w, cy + h, cx - w, cy + h, tpl, side); m.wall(cx - w, cy + h, cx - w, cy - h, tpl, side);
      m.thing({ x: cx, y: cy, angle: polyOf(k, i), type: ENGINE_THING.PolyAnchor });
      m.thing({ x: ROOM + poly.at[0], y: y0 + poly.at[1], angle: polyOf(k, i), type: ENGINE_THING.PolySpawn });
    });
    KINDS.forEach((r, c) => {
      for (let i = 0; i < PER_KIND; i++) m.thing({ x: ROOM + 1060 + c * 130, y: y0 + 100 + i * 110, angle: 0, type: 20000 + r, id: tidOf(k, c, i) });
    });
  }
  m.thing({ x: 256, y: H / 2, angle: 0, type: 1 });
  // [Doruk-Aksoy] A netgame's others, so none is telefragged by the next one joining.
  for (const [type, dy] of [[2, 128], [3, -128], [4, 256]]) m.thing({ x: 256, y: H / 2 + dy, angle: 0, type });
  return m;
}

// [Doruk-Aksoy] The noise wakes every walker, what starts at once moves then and the rest after RISE_AFTER, and at the end each lane's cvar is set to its walkers not in the room.
export function movingBehavior() {
  const run = (key) => LANES.flatMap((lane, k) => (lane[key]?.((n) => moverOf(k, n), (i) => polyOf(k, i)) || []).flatMap(([special, ...args]) => callSpecial(special, args)));
  const count = LANES.flatMap((lane, k) => [PCD.PUSHNUMBER, k, PCD.PUSHNUMBER, KINDS.length * PER_KIND, ...KINDS.flatMap((_, c) => Array.from({ length: PER_KIND }, (_v, i) =>
    [PCD.PUSHNUMBER, 0, PCD.PUSHNUMBER, tidOf(k, c, i), PCD.PUSHNUMBER, ROOM_TAG, PCD.THINGCOUNTSECTOR, PCD.SUBTRACT])).flat(), PCD.CALLFUNC, 2, ACSF.SetCVar, PCD.DROP]);
  return acsScripts([{ code: [...callSpecial(SPECIAL.NoiseAlert, [0, 0]), ...run("start"), PCD.DELAYDIRECT, RISE_AFTER, ...run("late"),
    PCD.DELAYDIRECT, COUNT_AFTER_TICS - RISE_AFTER, ...count, PCD.TERMINATE], open: false, number: RUN_SCRIPT }], LANES.map(cvarOf));
}

export function buildMovingWad() {
  return wad([...mapLumps("MAP01", buildMovingMap(), { behavior: movingBehavior() }), { name: "DECORATE", data: Buffer.from(decorate("+FUA_SMARTCHASE"), "latin1") },
    { name: "CVARINFO", data: Buffer.from(LANES.map((lane) => `server int ${cvarOf(lane)} = -1;\n`).join(""), "latin1") }]);
}

export const COUNTERS = LANES.map((lane) => ({ command: cvarOf(lane), label: `${lane.name} walkers not in the room after 50 s`,
  pattern: `"${cvarOf(lane)}" is "(-?\\d+)"`, ceiling: lane.left, floor: 0 }));
export const VANTAGES = [{ name: "room", at: { x: 256, y: (SPACE * LANES.length) / 2, z: 0, angle: 0, pitch: 0 } }];
export const SIDES = [{ name: "lanes", launchCvars: { ...MUTE, sv_nomonsters: 0, sv_fua_smartchase: 1, i_timescale: 6 }, commands: ["notarget", `puke ${RUN_SCRIPT}`] }];

runScenarioIfMain(import.meta.url, () => ({ name: "smartchasemoving", wad: buildMovingWad(), maps: ["MAP01"], vantages: VANTAGES,
  counter: COUNTERS, sides: SIDES, holdTics: COUNT_AFTER_TICS + 70 }), compareCounter);
