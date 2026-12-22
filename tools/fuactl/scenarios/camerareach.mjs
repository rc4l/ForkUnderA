// [Doruk-Aksoy] A camera texture in view while a platform no walk reaches moves in a closed room: exit 0 when the camera's pass leaves that platform dirty rather than rebaking it, as ZDCMP2's security screens rebaked the whole level each frame.
//
// usage:  node scenarios/camerareach.mjs [port]
import { UdmfMap, wad, mapLumps } from "../src/udmf.mjs";
import { runScenarioIfMain, compareEachLaunch } from "../src/template.mjs";
import { THING, SPECIAL } from "../src/doomnums.mjs";
import { acs0, PCD } from "../src/acs.mjs";
import * as cap from "../src/capture.mjs";

const CAMERA_TID = 5;
const PLAT_TAG = 2;
const ROOM = { heightceiling: 256, texturefloor: "FLOOR4_8", textureceiling: "CEIL3_5", lightlevel: 255 };

// [Doruk-Aksoy] The player's room, its east wall the camera's screen, and far off a room of its own with a platform that never stops.
export function buildCameraReachWad() {
  const m = new UdmfMap();
  m.room(0, 0, 1024, 1024, { ...ROOM, heightfloor: 0 }, (edge) => ({ side: { texturemiddle: edge === "east" ? "REACHCAM" : "STARTAN2" } }));
  m.thing({ x: 128, y: 512, angle: 0, type: 1 });
  m.thing({ x: 512, y: 512, height: 64, angle: 180, type: THING.MapSpot, id: CAMERA_TID });
  const far = m.room(8192, 0, 8704, 512, { ...ROOM, heightfloor: -64 }, () => ({ side: { texturemiddle: "STARTAN2" } }));
  m.block(8320, 128, 8576, 384, { ...ROOM, heightfloor: 0, id: PLAT_TAG }, far, () => ({ texturebottom: "STARTAN2" }));
  const behavior = acs0([PCD.PUSHNUMBER, CAMERA_TID, PCD.PUSHNUMBER, 0, PCD.PUSHNUMBER, 90, PCD.SETCAMERATOTEXTURE,
    PCD.LSPEC3DIRECT, SPECIAL.Plat_PerpetualRaise, PLAT_TAG, 16, 35, PCD.TERMINATE], ["REACHCAM"]);
  return wad([{ name: "ANIMDEFS", data: "cameratexture REACHCAM 256 128\n" }, ...mapLumps("MAP01", m, { behavior })]);
}

// [Doruk-Aksoy] fua_bake_dirty's count of sector invalidations that moved a plane, or null when the line is missing.
export function movedPlaneCount(text) {
  const m = /(\d+) moved a plane/.exec(text || "");
  return m ? Number(m[1]) : null;
}

// [Doruk-Aksoy] The verdict: no rebake of the unreached platform while the screen was watched.
export function judgeCameraReach(label, { before, after, seconds }) {
  if (before === null || after === null) return { line: `FAIL ${label}: fua_bake_dirty printed no moved-plane count`, failed: 1 };
  const rebaked = after - before;
  if (rebaked > 0) return { line: `FAIL ${label}: ${rebaked} rebakes of a platform no walk reached in ${seconds} s facing the camera's screen`, failed: 1 };
  return { line: `PASS ${label}: the unreached platform stayed dirty for ${seconds} s facing the camera's screen`, failed: 0 };
}

const SECONDS = 3;

export async function judgeLaunch(c, inst, label) {
  // [Doruk-Aksoy] Facing the screen, a second for the platform to start, then the count over the watch.
  await c.rpc("player.setpos", { x: 128, y: 512, z: 0, angle: 0, pitch: 0 });
  await cap.sleep(1000);
  const before = movedPlaneCount(await cap.exec(c, "fua_bake_dirty"));
  await cap.sleep(SECONDS * 1000);
  const after = movedPlaneCount(await cap.exec(c, "fua_bake_dirty"));
  return judgeCameraReach(label, { before, after, seconds: SECONDS });
}

runScenarioIfMain(import.meta.url, () => ({ name: "camerareach", wad: buildCameraReachWad(), maps: ["MAP01"], sides: [{ name: "vk" }], judgeLaunch }), compareEachLaunch);
