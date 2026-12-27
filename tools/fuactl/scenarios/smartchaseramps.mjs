// [Doruk-Aksoy] Two lanes of +FUA_SMARTCHASE walkers a Demon and a Mancubus wide below the player's room, each lane with a ramp they cannot get up near the player and a gentle one out of the way: once woken by sound every walker must come up the gentle one (features/smart-chase).
//
// usage:  node scenarios/smartchaseramps.mjs [port]
import { UdmfMap, wad, mapLumps, float } from "../src/udmf.mjs";
import { acsScripts, callSpecial, ACSF, PCD } from "../src/acs.mjs";
import { SPECIAL } from "../src/doomnums.mjs";
import { runScenarioIfMain, compareCounter, MUTE } from "../src/template.mjs";
import { decorate } from "./smartchase.mjs";

export const ROOM = 1024, LANE_LENGTH = 1600, LANE_WIDTH = 704, SPACE = 768, ROOM_TAG = 9, RUN_SCRIPT = 1;
export const COUNT_AFTER_TICS = 40 * 35;
const PER_KIND = 3, KINDS = [30, 48], TOP = 700, RUN = 400;
const WALL = { texturemiddle: "STARTAN2" };
const FLOOR = { heightfloor: 0, heightceiling: 256, texturefloor: "FLOOR4_8", textureceiling: "CEIL3_5", lightlevel: 192 };

// [Doruk-Aksoy] How deep the walkers stand below the room and how long the ramp they cannot climb is: a long one, and one shorter than either walker is wide.
export const LANES = [{ name: "long", drop: 160, steep: 190 }, { name: "short", drop: 40, steep: 44 }];
export const tidOf = (lane, kind, i) => 1000 * (lane + 1) + kind * 10 + i;
export const cvarOf = (lane) => `zx_ramps_${lane.name}`;

// [Doruk-Aksoy] The floor plane of a ramp falling east from 0 at x0 by `fall` for each unit.
export function rampFloor(x0, fall) {
  const n = Math.hypot(fall, 1);
  return { floorplane_a: float(fall / n), floorplane_b: float(0), floorplane_c: float(1 / n), floorplane_d: float(-fall * x0 / n) };
}

export function buildRampsMap() {
  const m = new UdmfMap(), H = SPACE * LANES.length, R = m.sector({ ...FLOOR, id: ROOM_TAG });
  m.wall(0, 0, 0, H, R, WALL); m.wall(0, H, ROOM, H, R, WALL); m.wall(ROOM, 0, 0, 0, R, WALL);
  LANES.forEach(({ drop, steep }, k) => {
    const y0 = SPACE * k + (SPACE - LANE_WIDTH) / 2, south = k === 0, xs = [0, TOP - RUN, TOP - steep, TOP, LANE_LENGTH];
    m.wall(ROOM, y0, ROOM, SPACE * k - (k ? (SPACE - LANE_WIDTH) / 2 : 0), R, WALL);
    if (k === LANES.length - 1) m.wall(ROOM, H, ROOM, y0 + LANE_WIDTH, R, WALL);
    const floor = m.sector(FLOOR), down = m.sector({ ...FLOOR, heightfloor: -drop });
    const wrong = m.sector({ ...FLOOR, ...rampFloor(ROOM + TOP - steep, drop / steep) }), right = m.sector({ ...FLOOR, ...rampFloor(ROOM + TOP - RUN, drop / RUN) });
    // [Doruk-Aksoy] The ramp that cannot be climbed lies on the player's side in both lanes.
    const near = [416, 576], far = [32, 192], ys = (south ? [0, ...far, ...near, LANE_WIDTH] : [0, ...near.map((y) => LANE_WIDTH - y).reverse(), ...far.map((y) => LANE_WIDTH - y).reverse(), LANE_WIDTH]);
    const pick = (i, j) => (i === 3 ? down : i === 0 ? floor : j === (south ? 1 : 3) ? right : i === 2 && j === (south ? 3 : 1) ? wrong : floor);
    m.tiles(xs.map((x) => ROOM + x), ys.map((y) => y0 + y), pick, WALL, (i) => (i < 0 ? R : null));
    KINDS.forEach((r, c) => {
      for (let i = 0; i < PER_KIND; i++) m.thing({ x: ROOM + 1060 + c * 150, y: y0 + 130 + i * 150, angle: 0, type: 20000 + r, id: tidOf(k, c, i) });
    });
  });
  m.thing({ x: 256, y: H / 2, angle: 0, type: 1 });
  return m;
}

// [Doruk-Aksoy] The noise wakes every walker, and at the end each lane's cvar is set to its walkers not in the room.
export function rampsBehavior() {
  const count = LANES.flatMap((lane, k) => [PCD.PUSHNUMBER, k, PCD.PUSHNUMBER, KINDS.length * PER_KIND, ...KINDS.flatMap((_, c) => Array.from({ length: PER_KIND }, (_v, i) =>
    [PCD.PUSHNUMBER, 0, PCD.PUSHNUMBER, tidOf(k, c, i), PCD.PUSHNUMBER, ROOM_TAG, PCD.THINGCOUNTSECTOR, PCD.SUBTRACT])).flat(), PCD.CALLFUNC, 2, ACSF.SetCVar, PCD.DROP]);
  return acsScripts([{ code: [...callSpecial(SPECIAL.NoiseAlert, [0, 0]), PCD.DELAYDIRECT, COUNT_AFTER_TICS, ...count, PCD.TERMINATE], open: false, number: RUN_SCRIPT }], LANES.map(cvarOf));
}

export function buildRampsWad() {
  return wad([...mapLumps("MAP01", buildRampsMap(), { behavior: rampsBehavior() }), { name: "DECORATE", data: Buffer.from(decorate("+FUA_SMARTCHASE"), "latin1") },
    { name: "CVARINFO", data: Buffer.from(LANES.map((lane) => `server int ${cvarOf(lane)} = -1;\n`).join(""), "latin1") }]);
}

export const COUNTERS = LANES.map((lane) => ({ command: cvarOf(lane), label: `${lane.name} ramp walkers not in the room after 40 s`,
  pattern: `"${cvarOf(lane)}" is "(-?\\d+)"`, ceiling: 0, floor: 0 }));
export const VANTAGES = [{ name: "room", at: { x: 256, y: (SPACE * LANES.length) / 2, z: 0, angle: 0, pitch: 0 } }];
export const SIDES = [{ name: "lanes", launchCvars: { ...MUTE, sv_nomonsters: 0, sv_fua_smartchase: 1, i_timescale: 6 }, commands: ["notarget", `puke ${RUN_SCRIPT}`] }];

runScenarioIfMain(import.meta.url, () => ({ name: "smartchaseramps", wad: buildRampsWad(), maps: ["MAP01"], vantages: VANTAGES,
  counter: COUNTERS, sides: SIDES, holdTics: COUNT_AFTER_TICS + 70 }), compareCounter);
