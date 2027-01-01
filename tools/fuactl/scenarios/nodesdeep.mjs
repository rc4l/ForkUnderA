// [Doruk-Aksoy] A map with two crossing walls a thirtieth of a unit long: exit 0 when the engine loads it and runs on. A cut near the end of so short a wall snaps to that end and leaves the wall as long as it was, so the node builder parted it again until the stack ended; now it stops at a depth, which nodes/too_deep counts, so a load that never got there proves nothing and fails.
//
// usage:  node scenarios/nodesdeep.mjs [port]
import * as cap from "../src/capture.mjs";
import { UdmfMap, wad, mapLumps } from "../src/udmf.mjs";
import { runScenarioIfMain, compareEachLaunch, MUTE } from "../src/template.mjs";
import { parseConsoleJson } from "../src/telemetry.mjs";

export const WALLS = [[500.06459045410156, 500.05659484863281, 500.03628540039062, 500.07966613769531], [500.07402038574219, 500.04904174804688, 500.04216003417969, 500.01846313476562]];
const COUNTER = "nodes/too_deep";

export function buildMap() {
  const m = new UdmfMap();
  const room = m.room(0, 0, 1024, 1024, { heightfloor: 0, heightceiling: 128, texturefloor: "FLAT5_1", textureceiling: "CEIL3_5", lightlevel: 176 }, () => ({ side: { texturemiddle: "STARTAN2" } }));
  for (const wall of WALLS) m.opening(...wall, room, room, {}, {});
  m.thing({ x: 128, y: 128, angle: 45, type: 1 });
  return m;
}

// [Doruk-Aksoy] The most parts any frame counted, 0 where the engine lists none.
export const deepParts = (text) => parseConsoleJson(text).find((r) => r.name === COUNTER)?.max ?? 0;

export function judgeDeep(label, parts) {
  return parts > 0 ? { line: `PASS ${label}: the engine loaded the map and ran on, ${parts} parts of its tree left whole`, failed: 0 }
    : { line: `FAIL ${label}: no part of the tree got too deep, so nothing was tried`, failed: 1 };
}

export async function judgeLaunch(c, inst, label) {
  await cap.exec(c, "map MAP01", { quietMs: 300 });
  await cap.waitInLevel(c);
  const parts = deepParts(await cap.exec(c, `fua_stats json ${COUNTER}`, cap.SLOW_COMMAND));
  await cap.waitTics(c, 35);
  return judgeDeep(label, parts);
}

// [Doruk-Aksoy] At 35 frames a second the counters' last 240 frames still have the load's.
runScenarioIfMain(import.meta.url, () => ({ name: "nodesdeep", wad: wad(mapLumps("MAP01", buildMap())), maps: ["MAP01"], sides: [{ name: "vk", launchCvars: { ...MUTE, cl_capfps: 1 } }], judgeLaunch }), compareEachLaunch);
