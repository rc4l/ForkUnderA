// [Doruk-Aksoy] A camera texture whose cone runs on through the wall it faces into a closed hall of 400 columns: exit 0 when its view derives only the columns of the room it sees, and a second screen behind the player, never drawn, does not have the material array filled over and over, as ZDCMP2's security screens did both.
//
// usage:  node scenarios/cameracull.mjs [port], or fuactl scenarios cameracull
import { UdmfMap, wad, mapLumps } from "../src/udmf.mjs";
import { runScenarioIfMain, compareEachLaunch } from "../src/template.mjs";
import { THING } from "../src/doomnums.mjs";
import { acs0, PCD } from "../src/acs.mjs";
import * as cap from "../src/capture.mjs";

const CAMERA_TID = 5;
const ROOM = { heightfloor: 0, heightceiling: 256, texturefloor: "FLOOR4_8", textureceiling: "CEIL3_5", lightlevel: 255 };
export const SEEN_COLUMNS = 3;
export const HIDDEN_COLUMNS = 400;

// [Doruk-Aksoy] The player's room, its north wall the screen, and the camera's room far east with three columns, a wall behind them and the hall beyond it.
export function buildCameraCullWad() {
  const m = new UdmfMap();
  m.room(0, 0, 512, 512, { ...ROOM, heightceiling: 128 }, (edge) => ({ side: { texturemiddle: { north: "FUACAM", south: "FUACAM2" }[edge] ?? "STARTAN2" } }));
  m.thing({ x: 256, y: 128, angle: 90, type: 1 });
  m.room(1792, 0, 2304, 512, ROOM, () => ({ side: { texturemiddle: "COMPBLUE" } }));
  m.thing({ x: 1856, y: 256, height: 32, angle: 0, type: THING.MapSpot, id: CAMERA_TID });
  for (let i = 0; i < SEEN_COLUMNS; i++) m.thing({ x: 2200, y: 160 + 96 * i, angle: 180, type: THING.TallGreenColumn });
  m.room(2368, -512, 3392, 1024, ROOM, () => ({ side: { texturemiddle: "COMPBLUE" } }));
  for (let i = 0; i < HIDDEN_COLUMNS; i++) m.thing({ x: 2432 + 48 * (i % 20), y: -208 + 48 * Math.floor(i / 20), angle: 180, type: THING.TallGreenColumn });
  // [Doruk-Aksoy] SetCameraToTexture(CAMERA_TID, "FUACAM", 90) from an OPEN script.
  const behavior = acs0([PCD.PUSHNUMBER, CAMERA_TID, PCD.PUSHNUMBER, 0, PCD.PUSHNUMBER, 90, PCD.SETCAMERATOTEXTURE, PCD.TERMINATE], ["FUACAM"]);
  return wad([{ name: "ANIMDEFS", data: "cameratexture FUACAM 256 128 fit 128 64\ncameratexture FUACAM2 256 128 fit 128 64\n" }, ...mapLumps("MAP01", m, { behavior })]);
}

// [Doruk-Aksoy] fua_sprite_sweep's camera line: the cone must hold the hall, or the test proves nothing, and the view derive the room's columns alone.
export function judgeCameraSweep(label, text) {
  const m = /last camera texture: (\d+) actors in its cone, (\d+) derived/.exec(text || "");
  if (!m) return { line: `FAIL ${label}: no camera texture was drawn`, failed: 1 };
  const [cone, derived] = [Number(m[1]), Number(m[2])];
  if (cone < HIDDEN_COLUMNS / 2) return { line: `FAIL ${label}: only ${cone} actors in the camera's cone, so the hall is not behind its wall`, failed: 1 };
  const failed = derived < SEEN_COLUMNS || derived > SEEN_COLUMNS + 1 ? 1 : 0;
  return { line: `${failed ? "FAIL" : "PASS"} ${label}: the camera's view derives ${derived} of the ${cone} actors in its cone, ${SEEN_COLUMNS} of them in the room it sees`, failed };
}

// [Doruk-Aksoy] fua_dg_dynstats' count of the array's fills: a handful as a small level comes up, where the undrawn screen's white slot asked for 120.
export const MOST_FILLS = 40;
export function judgeFills(label, text) {
  const m = /array built (\d+) times/.exec(text || "");
  if (!m) return { line: `PASS ${label}: no material array on this device`, failed: 0 };
  const failed = Number(m[1]) > MOST_FILLS ? 1 : 0;
  return { line: `${failed ? "FAIL" : "PASS"} ${label}: the material array was filled ${m[1]} times, ${MOST_FILLS} at most`, failed };
}

export async function judgeLaunch(c, inst, label) {
  await cap.waitTics(c, 140);
  const sweep = judgeCameraSweep(label, await cap.exec(c, "fua_sprite_sweep")), fills = judgeFills(label, await cap.exec(c, "fua_dg_dynstats"));
  return { line: `${sweep.line}\n${fills.line}`, failed: sweep.failed + fills.failed };
}

runScenarioIfMain(import.meta.url, () => ({ name: "cameracull", wad: buildCameraCullWad(), maps: ["MAP01"], sides: [{ name: "vk" }], judgeLaunch }), compareEachLaunch);
