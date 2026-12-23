// [Doruk-Aksoy] A camera sealed in a box far off, its picture on the far wall of a room of translucent panes: exit 0 when drawing the camera adds no translucent draws, as ZDCMP2's camera screen sorted every translucent surface of the level a second time.
//
// usage:  node scenarios/camerablends.mjs [port]
import { UdmfMap, wad, mapLumps } from "../src/udmf.mjs";
import { runScenarioIfMain, compareEachLaunch } from "../src/template.mjs";
import { THING } from "../src/doomnums.mjs";
import { acsScripts, PCD } from "../src/acs.mjs";
import { execSlow } from "../src/telemetry.mjs";
import { parseDynStats } from "../src/costs.mjs";
import { blendsSorted } from "./skyboxblends.mjs";
import * as cap from "../src/capture.mjs";

const ROOM = { heightfloor: 0, heightceiling: 192, texturefloor: "FLOOR4_8", textureceiling: "CEIL3_5", lightlevel: 192 };
const PANES = 8, SCREEN_ID = 2, CAMERA_TID = 5;
const CAMTEX = "BLNDCAM";

// [Doruk-Aksoy] Script 2 puts a plain wall where the picture was and script 3 puts the picture back, the two ways the camera pass is left out and drawn.
function screenTexture(index) {
  return [PCD.PUSHNUMBER, SCREEN_ID, PCD.PUSHNUMBER, 0, PCD.PUSHNUMBER, 1, PCD.PUSHNUMBER, index, PCD.SETLINETEXTURE, PCD.TERMINATE];
}

// [Doruk-Aksoy] The player's room with a row of half-alpha panes across it and the camera's picture on its east wall, and the camera's box far off, which reaches none of them.
export function buildCameraBlendsWad() {
  const m = new UdmfMap();
  const room = m.room(0, 0, 2048, 512, ROOM,
    (edge) => (edge === "east" ? { side: { texturemiddle: CAMTEX }, line: { id: SCREEN_ID } } : { side: { texturemiddle: "STARTAN2" } }));
  for (let i = 0; i < PANES; i++) {
    const x = 384 + i * 192;
    m.block(x, 64, x + 64, 448, ROOM, room, (edge) => (edge === "west" ? { texturemiddle: "BRICK1" } : {}), () => ({}),
      (edge) => (edge === "west" ? { alpha: 0.5 } : {}));
  }
  m.room(12288, 0, 12544, 256, ROOM, () => ({ side: { texturemiddle: "STARTAN2" } }));
  m.thing({ x: 128, y: 256, angle: 0, type: 1 });
  m.thing({ x: 12320, y: 128, height: 64, angle: 0, type: THING.MapSpot, id: CAMERA_TID });
  const open = [PCD.PUSHNUMBER, CAMERA_TID, PCD.PUSHNUMBER, 0, PCD.PUSHNUMBER, 90, PCD.SETCAMERATOTEXTURE, PCD.TERMINATE];
  const behavior = acsScripts([{ code: open }, { code: screenTexture(1), open: false, number: 2 }, { code: screenTexture(0), open: false, number: 3 }],
    [CAMTEX, "STARTAN2"]);
  return wad([{ name: "ANIMDEFS", data: `cameratexture ${CAMTEX} 256 128\n` }, ...mapLumps("MAP01", m, { behavior })]);
}

// [Doruk-Aksoy] The verdict: the camera pass ran with its picture shown, and the frame sorts as many translucent draws with it as without it.
export function judgeCameraBlends(label, { withCamera, withoutCamera, cameraDrawn }) {
  if (withCamera === null || withoutCamera === null) return { line: `FAIL ${label}: fua_stats printed no scene/blends_sorted`, failed: 1 };
  if (withoutCamera === 0) return { line: `FAIL ${label}: no translucent pane was drawn, so the test shows nothing`, failed: 1 };
  if (!cameraDrawn) return { line: `FAIL ${label}: no camera pass ran with the picture on the wall, so the test shows nothing`, failed: 1 };
  const added = withCamera - withoutCamera;
  if (added > 0) return { line: `FAIL ${label}: the camera pass sorted ${added} translucent draws beyond its reach (${withCamera} with it, ${withoutCamera} without)`, failed: 1 };
  return { line: `PASS ${label}: the camera pass added no translucent draws (${withCamera} with it, ${withoutCamera} without)`, failed: 0 };
}

async function readFrame(c, script) {
  await cap.exec(c, `puke ${script}`);
  await cap.sleep(700);
  const blends = blendsSorted(await execSlow(c, "fua_stats json scene/blends_sorted"));
  const passes = parseDynStats(await execSlow(c, "fua_dg_dynstats")).passList;
  return { blends, cameraDrawn: passes.some((p) => p.name === "camera") };
}

export async function judgeLaunch(c, inst, label) {
  // [Doruk-Aksoy] Facing the panes and the picture behind them, so the player's own pass draws both.
  await c.rpc("player.setpos", { x: 128, y: 256, z: 0, angle: 0, pitch: 0 });
  await cap.sleep(700);
  const without = await readFrame(c, 2);
  const shown = await readFrame(c, 3);
  return judgeCameraBlends(label, { withCamera: shown.blends, withoutCamera: without.blends, cameraDrawn: shown.cameraDrawn });
}

runScenarioIfMain(import.meta.url, () => ({ name: "camerablends", wad: buildCameraBlendsWad(), maps: ["MAP01"], sides: [{ name: "vk" }], judgeLaunch }), compareEachLaunch);
