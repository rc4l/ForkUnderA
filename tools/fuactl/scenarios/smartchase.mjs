// [Doruk-Aksoy] Seven lanes of +FUA_SMARTCHASE walkers off the player's room, each lane closed by something the plain chase stalls at (a cup open away from the player, narrow gaps, baffles, a shut door); once all are woken by sound, each lane's walkers still out of the room at the end are held under a ceiling (features/smart-chase).
//
// usage:  node scenarios/smartchase.mjs [port]
import { UdmfMap, wad, mapLumps } from "../src/udmf.mjs";
import { AcsScript, acsScripts, addToCVar, callSpecial, ACSF, PCD } from "../src/acs.mjs";
import { SPECIAL } from "../src/doomnums.mjs";
import { runScenarioIfMain, compareCounter, MUTE } from "../src/template.mjs";

export const ROOM = 1024, SPACE = 768, LANE_LENGTH = 1600, LANE_WIDTH = 704;
export const RUN_SCRIPT = 1, ATTACK_SCRIPT = 2;
// [Doruk-Aksoy] Count the walkers' missile moves, those in the lanes and those in the room, in a wad built with attacks, to compare the maps' pace of attack with the plain chase's.
export const ATTACK_CVARS = ["zx_lane_attacks", "zx_room_attacks"];
export const COUNT_AFTER_TICS = 90 * 35;
const HALF = LANE_WIDTH / 2, PER_KIND = 4;

// [Doruk-Aksoy] Walkers by radius: an Imp's, a Demon's and a Mancubus's, each at its own pace, with no attacks.
export const WALKERS = { 20: { speed: 8, tics: 3 }, 30: { speed: 10, tics: 2 }, 48: { speed: 8, tics: 4 } };

// [Doruk-Aksoy] Lines are measured from the room's edge and the lane's middle; `from` is where the walkers start, and `left` the most still out at the end.
export const LANES = [
  { name: "open", kinds: [20, 30, 48], left: 0 },
  { name: "cup", kinds: [20, 30, 48], walls: [[700, -220, 700, 220], [700, 220, 1500, 220], [700, -220, 1500, -220]], from: 800, left: 1 },
  { name: "gap64", kinds: [20, 30], walls: [[700, -HALF, 700, 180], [700, 244, 700, HALF]], left: 0 },
  { name: "zigzag", kinds: [20, 30, 48], walls: [[200, -HALF, 200, 192], [400, -192, 400, HALF], [600, -HALF, 600, 192], [800, -192, 800, HALF]], left: 2 },
  { name: "tight", kinds: [20, 30], walls: [[300, -HALF, 300, 278], [374, -278, 374, HALF], [448, -HALF, 448, 278], [522, -278, 522, HALF]], left: 1 },
  { name: "door", kinds: [20, 30, 48], walls: [[700, -HALF, 700, 100], [700, 228, 700, HALF]], door: [700, 100, 716, 228], left: 2 },
  { name: "two", kinds: [20, 30], walls: [[700, -HALF, 700, -300], [700, -140, 700, 120], [700, 184, 700, HALF]], left: 0 },
];
export const tidOf = (lane, kind, i) => 1000 * (lane + 1) + kind * 10 + i;
export const tagOf = (lane) => 10 + lane;
export const cvarOf = (lane) => `zx_lane_${lane.name}`;
const DOOR = { special: SPECIAL.Door_Raise ?? 12, arg0: 0, arg1: 64, arg2: 150, playeruse: true, monsteractivate: true, repeatspecial: true };

// [Doruk-Aksoy] What buildLanesMap and buildLanesWad build unless told otherwise: the lanes with their walkers by kind, how many of each, where they stand, how high the ceiling is, and what the script does after some tics.
const SPEC = { lanes: LANES, walkers: WALKERS, perKind: PER_KIND, space: SPACE, length: LANE_LENGTH, width: LANE_WIDTH, ceiling: 128,
  place: (lane, kind, c, i) => [(lane.from ?? 1000) + 60 + c * 130 + (kind === 48 ? 20 : 0), -165 + i * 110], later: [] };

export function buildLanesMap(spec = {}) {
  const { lanes, perKind, space, length, width, ceiling, place } = { ...SPEC, ...spec };
  const m = new UdmfMap(), H = space * lanes.length, half = width / 2, tex = { texturemiddle: "STARTAN2" };
  const lit = { heightfloor: 0, heightceiling: ceiling, texturefloor: "FLOOR4_8", textureceiling: "CEIL3_5", lightlevel: 192 };
  const R = m.sector(lit);
  m.wall(0, 0, 0, H, R, tex); m.wall(0, H, ROOM, H, R, tex); m.wall(ROOM, 0, 0, 0, R, tex);
  let y = H;
  for (let k = lanes.length - 1; k >= 0; k--) {
    const lane = lanes[k], yc = space * k + space / 2, y0 = yc - half, y1 = yc + half, x1 = ROOM + length, S = m.sector({ ...lit, id: tagOf(k) });
    m.wall(ROOM, y, ROOM, y1, R, tex);
    m.opening(ROOM, y1, ROOM, y0, R, S);
    y = y0;
    m.wall(ROOM, y1, x1, y1, S, tex); m.wall(x1, y1, x1, y0, S, tex); m.wall(x1, y0, ROOM, y0, S, tex);
    for (const [ax, ay, bx, by, props] of lane.walls || []) m.opening(ROOM + ax, yc + ay, ROOM + bx, yc + by, S, S, {}, {}, props ?? { blocking: true });
    // [Doruk-Aksoy] Sectors inside the lane with a floor and ceiling of their own, whose north and south sides block unless it says open.
    for (const { box: [ax, ay, bx, by], sector, line, open } of [...(lane.door ? [{ box: lane.door, sector: { heightceiling: 0 }, line: DOOR }] : []), ...(lane.parts || [])]) {
      const D = m.sector({ ...lit, ...sector }), corners = [[ax, ay], [bx, ay], [bx, by], [ax, by]].map(([x, h]) => [ROOM + x, yc + h]);
      corners.forEach((p, i) => m.opening(...p, ...corners[(i + 1) % 4], S, D, { texturetop: "BIGDOOR2" }, {}, i % 2 ? line ?? {} : open ? {} : { blocking: true }));
    }
    lane.kinds.forEach((kind, c) => {
      for (let i = 0; i < perKind; i++) {
        const [x, dy] = place(lane, kind, c, i);
        m.thing({ x: ROOM + x, y: yc + dy, angle: 0, type: 20000 + kind, id: tidOf(k, c, i) });
      }
    });
  }
  m.wall(ROOM, y, ROOM, 0, R, tex);
  m.thing({ x: 256, y: H / 2, angle: 0, type: 1 });
  // [Doruk-Aksoy] A start each for a netgame's other players, who else spawn inside the first and kill them.
  for (const [type, dy] of [[2, 128], [3, -128], [4, 256]]) m.thing({ x: 256, y: H / 2 + dy, angle: 0, type });
  return m;
}

export const decorate = (flag, attacks = false, walkers = WALKERS, chase = "A_Chase") => Object.entries(walkers).map(([kind, { radius = kind, height = 56, speed, tics, flags }]) => `Actor ZxWalk${kind} ${20000 + Number(kind)}
{
  Monster
  Health 1000
  Radius ${radius}
  Height ${height}
  Speed ${speed}
  ${flag}
${flags ? `  ${flags}\n` : ""}  States
  {
  Spawn:
    TROO A 10 A_Look
    Loop
  See:
    TROO AABBCCDD ${tics} ${chase}
    Loop
${attacks ? `  Missile:
    TROO E 8 ACS_ExecuteAlways(${ATTACK_SCRIPT}, 0)
    Goto See
` : ""}  }
}
`).join("");

// [Doruk-Aksoy] The player's noise wakes every walker, and COUNT_AFTER_TICS later each lane's cvar is set to its walkers still in the lane; later holds specials run on the way, as [tics, special, args].
export function lanesBehavior(spec = {}) {
  const { lanes, perKind, later } = { ...SPEC, ...spec };
  const count = lanes.flatMap((lane, k) => [PCD.PUSHNUMBER, k, PCD.PUSHNUMBER, 0, ...lane.kinds.flatMap((_, c) => Array.from({ length: perKind }, (_v, i) =>
    [PCD.PUSHNUMBER, 0, PCD.PUSHNUMBER, tidOf(k, c, i), PCD.PUSHNUMBER, tagOf(k), PCD.THINGCOUNTSECTOR, PCD.ADD])).flat(), PCD.CALLFUNC, 2, ACSF.SetCVar, PCD.DROP]);
  let now = 0;
  const steps = later.flatMap(([at, special, args]) => { const wait = at - now; now = at; return [PCD.DELAYDIRECT, wait, ...callSpecial(special, args)]; });
  return acsScripts([{ code: [...callSpecial(SPECIAL.NoiseAlert, [0, 0]), ...steps, PCD.DELAYDIRECT, COUNT_AFTER_TICS - now, ...count, PCD.TERMINATE], open: false, number: RUN_SCRIPT },
    { code: (at) => new AcsScript().emit(PCD.PUSHNUMBER, 0, PCD.GETACTORX, PCD.PUSHNUMBER, ROOM << 16, PCD.LT).jump(PCD.IFGOTO, "room")
      .emit(...addToCVar(lanes.length, 1), PCD.TERMINATE).label("room").emit(...addToCVar(lanes.length + 1, 1), PCD.TERMINATE).words(at), open: false, number: ATTACK_SCRIPT }], [...lanes.map(cvarOf), ...ATTACK_CVARS]);
}

// [Doruk-Aksoy] One map of lanes as wad lumps, its script with it.
export const lanesMapLumps = (map, spec = {}) => mapLumps(map, buildLanesMap(spec), { behavior: lanesBehavior(spec) });
// [Doruk-Aksoy] What the lanes' maps need besides themselves: the walkers and a cvar for each lane, with a MAPINFO lump when one is given.
export function lanesDefinitions(flag, { lanes = LANES, walkers = WALKERS, attacks = false, mapinfo = null, chase } = {}) {
  const cvarinfo = lanes.map((lane) => `server int ${cvarOf(lane)} = -1;\n`).join("") + ATTACK_CVARS.map((v) => `server int ${v} = 0;\n`).join("");
  return [...(mapinfo ? [{ name: "MAPINFO", data: Buffer.from(mapinfo, "latin1") }] : []), { name: "DECORATE", data: Buffer.from(decorate(flag, attacks, walkers, chase), "latin1") },
    { name: "CVARINFO", data: Buffer.from(cvarinfo, "latin1") }];
}
// [Doruk-Aksoy] The lanes on each of the maps.
export function buildLanesWad(flag = "+FUA_SMARTCHASE", { attacks = false, maps = ["MAP01"], mapinfo = null, chase } = {}) {
  return wad([...maps.flatMap((map) => lanesMapLumps(map)), ...lanesDefinitions(flag, { attacks, mapinfo, chase })]);
}

export const laneCounter = (lane) => ({ command: cvarOf(lane), label: `${lane.name} walkers still out after 90 s`,
  pattern: `"${cvarOf(lane)}" is "(-?\\d+)"`, ceiling: lane.left, floor: lane.stay ?? 0 });
export const COUNTERS = LANES.map(laneCounter);
export const VANTAGES = [{ name: "room", at: { x: 256, y: (SPACE * LANES.length) / 2, z: 0, angle: 0, pitch: 0 } }];
// [Doruk-Aksoy] Monsters on and notarget toggled off, as the launch sets both, and the clock at six times real time.
export const SIDES = [{ name: "lanes", launchCvars: { ...MUTE, sv_nomonsters: 0, sv_fua_smartchase: 1, i_timescale: 6 }, commands: ["notarget", `puke ${RUN_SCRIPT}`] }];

runScenarioIfMain(import.meta.url, () => ({ name: "smartchase", wad: buildLanesWad(), maps: ["MAP01"], vantages: VANTAGES,
  counter: COUNTERS, sides: SIDES, holdTics: COUNT_AFTER_TICS + 70 }), compareCounter);
