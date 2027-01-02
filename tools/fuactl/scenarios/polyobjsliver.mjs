// [Doruk-Aksoy] Two polyobjects in one subsector, one with a side a few thousandths of a unit long across the other's slanted wall: exit 0 when the engine draws each such pair, where cutting that side into itself forever overflowed the stack (judged against ours alone, since UZDoom's node builder has the same cut).
//
// usage:  node scenarios/polyobjsliver.mjs [port]
import { UdmfMap, wad, mapLumps } from "../src/udmf.mjs";
import { runScenarioIfMain, compareEachLaunch } from "../src/template.mjs";
import { SPECIAL, ENGINE_THING } from "../src/doomnums.mjs";
import { parseConsoleJson, execSlow } from "../src/telemetry.mjs";
import * as cap from "../src/capture.mjs";

const ROOM = { heightfloor: 0, heightceiling: 256, texturefloor: "FLOOR4_8", textureceiling: "CEIL3_5", lightlevel: 255 };
const WALL = { texturemiddle: "STARTAN2" };
export const COUNTER = "copy/poly_built";
export const RAW = 1 / 65536;

// [Doruk-Aksoy] The pairs, found by running the node builder over random ones: a triangle (w, 0) (0, h) (-w, -h), and another with the ends of its tiny side (raw 1/65536 units) and its far corner (units) from the middle of the first's slanted wall.
export const PAIRS = [
  { w: 40, h: 56, near: [-6, -5], far: [379, 349], corner: [-32, 24] },
  { w: 40, h: 56, near: [-6, -4], far: [2062, 1757], corner: [16, 24] },
  { w: 32, h: 40, near: [-6, -3], far: [2693, 2246], corner: [8, 16] },
  { w: 80, h: 72, near: [-8, -2], far: [1333, 1653], corner: [-40, -8] },
];

// [Doruk-Aksoy] A pair's two triangles, counter-clockwise so every face points out.
export function trianglesOf({ w, h, near, far, corner }) {
  const at = ([x, y], unit) => [w / 2 + x * unit, h / 2 + y * unit];
  return [[[w, 0], [0, h], [-w, -h]], [at(near, RAW), at(far, RAW), at(corner, 1)]];
}

const roomX = (i) => i * 1088;
export const VIEWS = PAIRS.map((_, i) => ({ x: roomX(i) + 512, y: 96, z: 0, angle: 90, pitch: 0 }));

export function buildPolyobjSliverWad() {
  const m = new UdmfMap();
  PAIRS.forEach((pair, i) => {
    m.room(roomX(i), 0, roomX(i) + 1024, 1024, ROOM, () => ({ side: WALL }));
    trianglesOf(pair).forEach((corners, k) => {
      const po = i * 2 + k + 1, x = (po - 1) * 512, y = 2048;
      const tpl = m.room(x, y, x + 384, y + 384, ROOM, () => ({ side: WALL }));
      const placed = corners.map(([cx, cy]) => [x + 192 + cx, y + 192 + cy]);
      placed.forEach(([ax, ay], n) => m.wall(ax, ay, ...placed[(n + 1) % 3], tpl, { texturemiddle: "BIGDOOR1" }, n === 0 ? { special: SPECIAL.Polyobj_StartLine, arg0: po } : {}));
      m.thing({ x: x + 192, y: y + 192, angle: po, type: ENGINE_THING.PolyAnchor });
      m.thing({ x: roomX(i) + 512, y: 512, angle: po, type: ENGINE_THING.PolySpawn });
    });
  });
  m.thing({ x: VIEWS[0].x, y: VIEWS[0].y, angle: 90, type: 1 });
  return wad(mapLumps("MAP01", m));
}

// [Doruk-Aksoy] The faults in how many of the pairs were drawn before the engine stopped answering, and in the BSPs it counted building.
export function judgePairs(drawn, built) {
  if (drawn < PAIRS.length) return [`the engine stopped answering at pair ${drawn + 1}`];
  return built > 0 ? [] : [`no ${COUNTER}, so no pair was built`];
}

export async function judgeLaunch(c, inst, label) {
  let drawn = 0, built = 0;
  try {
    for (const at of VIEWS) {
      await c.rpc("player.setpos", at);
      await cap.waitTics(c, 10);
      drawn++;
    }
    built = (parseConsoleJson(await execSlow(c, `fua_stats json ${COUNTER}`)).find((r) => r.name === COUNTER) || {}).max ?? 0;
  } catch (e) {
    if (drawn === PAIRS.length) throw e;
  }
  const faults = judgePairs(drawn, built);
  return { line: faults.length ? `FAIL ${label}: ${faults.join("; ")}` : `PASS ${label}: ${drawn} pairs drawn`, failed: faults.length ? 1 : 0 };
}

runScenarioIfMain(import.meta.url, () => ({ name: "polyobjsliver", wad: buildPolyobjSliverWad(), maps: ["MAP01"], sides: [{ name: "vk" }], judgeLaunch }), compareEachLaunch);
