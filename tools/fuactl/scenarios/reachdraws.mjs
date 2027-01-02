// [Doruk-Aksoy] A room, its skybox and a field of rooms neither can see: exit 0 when each view sends the GPU the vertices its walk reached, not the whole level's.
//
// usage:  node scenarios/reachdraws.mjs [port]
import { UdmfMap, wad, mapLumps } from "../src/udmf.mjs";
import { runScenarioIfMain, compareEachLaunch } from "../src/template.mjs";
import { THING } from "../src/doomnums.mjs";
import { parseConsoleJson, execSlow } from "../src/telemetry.mjs";
import * as cap from "../src/capture.mjs";

const ROOM = { heightfloor: 0, heightceiling: 256, texturefloor: "FLOOR4_8", textureceiling: "CEIL3_5", lightlevel: 255 };
const WALL = { texturemiddle: "STARTAN2" };
export const COUNTER = "draw/world_verts";
// [Doruk-Aksoy] Hidden rooms a side of the field, and the share of the level a frame of two views may send.
export const FIELD = 24, MOST = 0.2;

export function buildReachDrawsWad() {
  const m = new UdmfMap();
  m.room(0, 0, 512, 512, { ...ROOM, textureceiling: "F_SKY1" }, () => ({ side: WALL }));
  m.room(1024, 0, 1536, 512, ROOM, () => ({ side: { texturemiddle: "BROWN1" } }));
  m.thing({ x: 1280, y: 256, height: 128, angle: 90, type: THING.SkyViewpoint, id: 0 });
  // [Doruk-Aksoy] Two wall textures by turns, so a material's pieces lie all over the field and the start room's among them.
  for (let i = 0; i < FIELD; i++) for (let j = 0; j < FIELD; j++)
    m.room(2048 + i * 128, j * 128, 2112 + i * 128, 64 + j * 128, ROOM, () => ({ side: (i + j) % 2 ? WALL : { texturemiddle: "BROWN1" } }));
  m.thing({ x: 256, y: 96, angle: 90, type: 1 });
  return wad(mapLumps("MAP01", m));
}

// [Doruk-Aksoy] The faults in the vertices a frame sent with the walk's runs and, for the same views, with the level whole.
export function judgeSent(reached, whole) {
  if (Number.isNaN(reached) || Number.isNaN(whole)) return [`no counter ${COUNTER}`];
  if (whole <= 0 || reached <= 0) return [`nothing drawn: ${reached} and ${whole} vertices`];
  return reached > whole * MOST ? [`${reached} of the ${whole} vertices of the whole level sent for rooms that hold few of them`] : [];
}

export async function judgeLaunch(c, inst, label) {
  const sample = async (on) => {
    await cap.exec(c, `fua_dg_reachdraws ${on}`);
    await cap.waitTics(c, 10);
    return (parseConsoleJson(await execSlow(c, `fua_stats json ${COUNTER}`)).find((r) => r.name === COUNTER) || {}).last ?? NaN;
  };
  await c.rpc("player.setpos", { x: 256, y: 96, z: 0, angle: 90, pitch: -20 });
  const reached = await sample(1), whole = await sample(0);
  await cap.exec(c, "fua_dg_reachdraws 1");
  const faults = judgeSent(reached, whole);
  return { line: faults.length ? `FAIL ${label}: ${faults.join("; ")}` : `PASS ${label}: ${reached} vertices sent of ${whole}`, failed: faults.length ? 1 : 0 };
}

runScenarioIfMain(import.meta.url, () => ({ name: "reachdraws", wad: buildReachDrawsWad(), maps: ["MAP01"], sides: [{ name: "vk" }], judgeLaunch }), compareEachLaunch);
