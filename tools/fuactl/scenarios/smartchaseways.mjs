// [Doruk-Aksoy] Four rooms in a row that only the player's own walk shows a way through: over a straight and then a bent bridge of actors, and through a teleport line; once the player has walked it, +FUA_SMARTCHASE walkers appear in the first three rooms and wake, and those not in the last room at the end are held under a ceiling (features/smart-chase).
//
// usage:  node scenarios/smartchaseways.mjs [port]
import { UdmfMap, wad, mapLumps } from "../src/udmf.mjs";
import { AcsScript, acsScripts, callFunc, callSpecial, ACSF, PCD } from "../src/acs.mjs";
import { SPECIAL } from "../src/doomnums.mjs";
import { runScenarioIfMain, compareCounter, MUTE } from "../src/template.mjs";
import { decorate } from "./smartchase.mjs";

export const HEIGHT = 704, PIT = -512, LAST_TAG = 9, LANDING_TAG = 7, RUN_SCRIPT = 1, COUNT_AFTER_TICS = 150 * 35;
const BRIDGE = { type: 5061, height: 8 }, TELEPORT_DEST = 14, ALCOVE = [2300, 2428, 64], PACE = 10;
// [Doruk-Aksoy] Where each room begins and ends, pits between the first three and a window nobody fits through before the last.
export const ROOMS = [{ name: "bridge", x: [0, 640] }, { name: "bent", x: [896, 1536] }, { name: "teleport", x: [2048, 2688] }, { name: "last", x: [2688, 3328] }];
export const BRIDGES = [...[672, 736, 800, 864].map((x) => [x, 176]), ...[1568, 1632, 1696, 1760].map((x) => [x, 528]), ...[464, 400, 336, 272, 208].map((y) => [1760, y]), ...[1824, 1888, 1952, 2016].map((x) => [x, 208])];
// [Doruk-Aksoy] The player's walk, one axis at a time; the last leg but one ends beyond the teleport line.
export const WALK = [["y", 176], ["x", 1216], ["y", 528], ["x", 1760], ["y", 208], ["x", 2364], ["south", 2700], ["x", 3200]];
const START = [200, 352];
export const WALKERS = [[20, 4], [30, 4], [48, 2]];
export const tidOf = (room, kind, i) => 1000 * (room + 1) + kind * 10 + i;
export const cvarOf = (room) => `zx_ways_${room.name}`;

export function buildWaysMap() {
  const m = new UdmfMap(), tex = { texturemiddle: "STARTAN2" }, sides = { texturebottom: "STARTAN2", texturetop: "STARTAN2" };
  const lit = { heightfloor: 0, heightceiling: 256, texturefloor: "FLOOR4_8", textureceiling: "CEIL3_5", lightlevel: 192 };
  const xs = [0, 640, 896, 1536, 2048, 2688, 3328];
  const at = xs.slice(0, -1).map((_x, i) => m.sector({ ...lit, ...(i === 1 || i === 3 ? { heightfloor: PIT } : {}), id: i === 5 ? LAST_TAG : 0 }));
  m.wall(0, 0, 0, HEIGHT, at[0], tex);
  m.wall(xs.at(-1), HEIGHT, xs.at(-1), 0, at.at(-1), tex);
  at.forEach((sector, i) => {
    const [x0, x1] = [xs[i], xs[i + 1]];
    m.wall(x0, HEIGHT, x1, HEIGHT, sector, tex);
    if (i !== 4) m.wall(x1, 0, x0, 0, sector, tex);
    if (i > 0) m.opening(x0, HEIGHT, x0, 0, at[i - 1], sector, sides, sides, i === 5 ? { blocking: true } : {});
  });
  const [a0, a1, deep] = ALCOVE, C = at[4];
  m.wall(xs[5], 0, a1, 0, C, tex); m.wall(a0, 0, xs[4], 0, C, tex);
  m.opening(a1, 0, a0, 0, C, C, {}, {}, { special: SPECIAL.Teleport ?? 70, arg0: LANDING_TAG, playercross: true, monstercross: true, repeatspecial: true });
  m.wall(a0, -deep, a0, 0, C, tex); m.wall(a1, 0, a1, -deep, C, tex); m.wall(a1, -deep, a0, -deep, C, tex);
  m.thing({ x: START[0], y: START[1], angle: 0, type: 1 });
  m.thing({ x: 2900, y: 352, angle: 0, type: TELEPORT_DEST, id: LANDING_TAG });
  for (const [x, y] of BRIDGES) m.thing({ x, y, height: -PIT - BRIDGE.height, angle: 0, type: BRIDGE.type });
  return m;
}

export const walkersOf = (room) => WALKERS.flatMap(([kind, count], c) => Array.from({ length: count }, (_v, i) => ({ kind, tid: tidOf(room, kind, i), x: ROOMS[room].x[0] + 120 + c * 130, y: 120 + i * 130 })));

// [Doruk-Aksoy] The player is pushed along WALK, then the walkers appear and are woken, and at the end each room's cvar is set to its walkers not in the last one.
export function waysBehavior() {
  const code = (at) => {
    const s = new AcsScript();
    let [x, y] = START;
    WALK.forEach(([axis, goal], k) => {
      const south = axis === "south", get = axis === "y" ? PCD.GETACTORY : PCD.GETACTORX, up = south || goal > (axis === "y" ? y : x);
      const v = (up ? PACE : -PACE) << 16;
      s.label(`leg${k}`).emit(PCD.PUSHNUMBER, 0, get, PCD.PUSHNUMBER, goal << 16, up ? PCD.LT : PCD.GT).jump(PCD.IFNOTGOTO, `end${k}`)
        .emit(...callFunc(ACSF.SetActorVelocity, [0, axis === "x" ? v : 0, axis === "y" ? v : south ? -PACE << 16 : 0, 0, 0, 0]), PCD.DROP, PCD.DELAYDIRECT, 1).jump(PCD.GOTO, `leg${k}`)
        .label(`end${k}`).emit(...callFunc(ACSF.SetActorVelocity, [0, 0, 0, 0, 0, 0]), PCD.DROP, PCD.DELAYDIRECT, 1);
      if (axis === "y") y = goal; else x = goal;
    });
    for (let r = 0; r < 3; r++) for (const w of walkersOf(r)) s.emit(...callFunc(ACSF.SpawnForced, [WALKERS.findIndex(([kind]) => kind === w.kind), w.x << 16, w.y << 16, 0, w.tid, 0]), PCD.DROP);
    s.emit(PCD.DELAYDIRECT, 5, ...callSpecial(SPECIAL.NoiseAlert, [0, 0]), PCD.DELAYDIRECT, COUNT_AFTER_TICS);
    for (let r = 0; r < 3; r++) {
      const walkers = walkersOf(r);
      s.emit(PCD.PUSHNUMBER, WALKERS.length + r, PCD.PUSHNUMBER, walkers.length, ...walkers.flatMap((w) => [PCD.PUSHNUMBER, 0, PCD.PUSHNUMBER, w.tid, PCD.PUSHNUMBER, LAST_TAG, PCD.THINGCOUNTSECTOR, PCD.SUBTRACT]), PCD.CALLFUNC, 2, ACSF.SetCVar, PCD.DROP);
    }
    return s.emit(PCD.TERMINATE).words(at);
  };
  // [Doruk-Aksoy] SetCVar and SpawnForced share the strings, the classes first.
  return acsScripts([{ code, open: false, number: RUN_SCRIPT }], [...WALKERS.map(([kind]) => `ZxWalk${kind}`), ...ROOMS.slice(0, 3).map(cvarOf)]);
}

export function buildWaysWad() {
  return wad([...mapLumps("MAP01", buildWaysMap(), { behavior: waysBehavior() }), { name: "DECORATE", data: Buffer.from(decorate("+FUA_SMARTCHASE"), "latin1") },
    { name: "CVARINFO", data: Buffer.from(ROOMS.slice(0, 3).map((room) => `server int ${cvarOf(room)} = -1;\n`).join(""), "latin1") }]);
}

export const COUNTERS = ROOMS.slice(0, 3).map((room) => ({ command: cvarOf(room), label: `${room.name} walkers not in the last room after ${COUNT_AFTER_TICS / 35} s`,
  pattern: `"${cvarOf(room)}" is "(-?\\d+)"`, ceiling: 4, floor: 0 }));
export const SIDES = [{ name: "ways", launchCvars: { ...MUTE, sv_nomonsters: 0, sv_fua_smartchase: 1, i_timescale: 6 }, commands: ["notarget", `puke ${RUN_SCRIPT}`] }];

runScenarioIfMain(import.meta.url, () => ({ name: "smartchaseways", wad: buildWaysWad(), maps: ["MAP01"], vantages: [{ name: "start", at: { x: START[0], y: START[1], z: 0, angle: 0, pitch: 0 } }],
  counter: COUNTERS, sides: SIDES, holdTics: COUNT_AFTER_TICS + 700 }), compareCounter);
