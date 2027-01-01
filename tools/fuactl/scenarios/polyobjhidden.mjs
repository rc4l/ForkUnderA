// [Doruk-Aksoy] Two polyobjects turning forever: exit 0 when no polyobject BSP is built while the player stands in a room that cannot see them, and some are once they stand beside them.
//
// usage:  node scenarios/polyobjhidden.mjs [port]
import { UdmfMap, wad, mapLumps } from "../src/udmf.mjs";
import { runScenarioIfMain, compareEachLaunch } from "../src/template.mjs";
import { SPECIAL, ENGINE_THING } from "../src/doomnums.mjs";
import { acs0, callSpecial, PCD } from "../src/acs.mjs";
import { parseConsoleJson, execSlow } from "../src/telemetry.mjs";
import * as cap from "../src/capture.mjs";

const ROOM = { heightfloor: 0, heightceiling: 256, texturefloor: "FLOOR4_8", textureceiling: "CEIL3_5", lightlevel: 255 };
const WALL = { texturemiddle: "STARTAN2" };
export const COUNTER = "copy/poly_built";
// [Doruk-Aksoy] Where the player hides and where they watch, the polyobjects turning before them there.
export const HIDDEN = { x: 256, y: 96, z: 0, angle: 90, pitch: 0 };
export const WATCHING = { x: 2560, y: 96, z: 0, angle: 90, pitch: 0 };
export const SPAWNS = [[2432, 512], [2688, 512]];

export function buildPolyobjHiddenWad() {
  const m = new UdmfMap();
  m.room(0, 0, 512, 512, ROOM, () => ({ side: WALL }));
  m.room(2048, 0, 3072, 1024, ROOM, () => ({ side: WALL }));
  m.thing({ x: HIDDEN.x, y: HIDDEN.y, angle: 90, type: 1 });
  SPAWNS.forEach(([sx, sy], i) => {
    const po = i + 1, x = 4096 + i * 512;
    const tpl = m.room(x, 0, x + 256, 256, ROOM, () => ({ side: WALL }));
    // [Doruk-Aksoy] A 128 by 8 box walked counter-clockwise so every face points out, turning about its middle.
    const box = [[x + 64, 124], [x + 192, 124], [x + 192, 132], [x + 64, 132]];
    box.forEach(([ax, ay], k) => m.wall(ax, ay, ...box[(k + 1) % 4], tpl, { texturemiddle: "BIGDOOR1" }, k === 0 ? { special: SPECIAL.Polyobj_StartLine, arg0: po } : {}));
    m.thing({ x: x + 128, y: 128, angle: po, type: ENGINE_THING.PolyAnchor });
    m.thing({ x: sx, y: sy, angle: po, type: ENGINE_THING.PolySpawn });
  });
  // [Doruk-Aksoy] An angle of 255 turns forever.
  const behavior = acs0([...SPAWNS.flatMap((_, i) => callSpecial(SPECIAL.Polyobj_RotateLeft, [i + 1, 32, 255])), PCD.TERMINATE]);
  return wad(mapLumps("MAP01", m, { behavior }));
}

// [Doruk-Aksoy] The faults in the built counts sampled hidden and watching, NaN where the engine has no such counter.
export function judgeBuilt(hidden, watching) {
  if ([...hidden, ...watching].some(Number.isNaN)) return [`no counter ${COUNTER}`];
  const faults = [];
  if (hidden.some((n) => n !== 0)) faults.push(`built ${hidden.join(", ")} a frame while no polyobject could be seen`);
  if (!watching.some((n) => n > 0)) faults.push("built none beside the polyobjects");
  return faults;
}

export async function judgeLaunch(c, inst, label) {
  const sample = async (at) => {
    await c.rpc("player.setpos", at);
    await cap.waitTics(c, 10);
    const got = [];
    for (let i = 0; i < 5; i++) {
      await cap.waitTics(c, 3);
      got.push((parseConsoleJson(await execSlow(c, `fua_stats json ${COUNTER}`)).find((r) => r.name === COUNTER) || {}).last ?? NaN);
    }
    return got;
  };
  // [Doruk-Aksoy] Watched first, since a counter is made the first time it counts.
  const watching = await sample(WATCHING), hidden = await sample(HIDDEN);
  const faults = judgeBuilt(hidden, watching);
  return { line: faults.length ? `FAIL ${label}: ${faults.join("; ")}` : `PASS ${label}: none built hidden, up to ${Math.max(...watching)} a frame beside them`, failed: faults.length ? 1 : 0 };
}

runScenarioIfMain(import.meta.url, () => ({ name: "polyobjhidden", wad: buildPolyobjHiddenWad(), maps: ["MAP01"], sides: [{ name: "vk" }], judgeLaunch }), compareEachLaunch);
