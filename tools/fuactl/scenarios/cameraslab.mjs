// [MGOOOOOO] Two camera screens showing one room, one on a wall and one on a 3D floor's side, whose texture comes from the control line: exit 0 when both go dark as the room does.
//
// usage:  node scenarios/cameraslab.mjs [port]
import path from "node:path";
import { UdmfMap, wad, mapLumps } from "../src/udmf.mjs";
import { runScenarioIfMain, compareEachLaunch } from "../src/template.mjs";
import { SPECIAL, THING } from "../src/doomnums.mjs";
import { acsScripts, callSpecial, PCD } from "../src/acs.mjs";
import { captureVulkan } from "../src/shot.mjs";
import { decodePNG, boxDiffMax } from "../src/pngcore.mjs";
import { tempDir } from "../src/tempdir.mjs";
import * as cap from "../src/capture.mjs";

const CAMERA = 5, WATCHED = 10, SLAB = 11, DARKER = 2;
const ROOM = { heightfloor: 0, heightceiling: 128, texturefloor: "FLOOR4_8", textureceiling: "CEIL3_5", lightlevel: 192 };
const WALLS = { texturemiddle: "STARTAN2" }, STEPS = { texturebottom: "STARTAN2", texturetop: "STARTAN2" };
const screenOn = (name) => [PCD.PUSHNUMBER, CAMERA, PCD.PUSHNUMBER, name, PCD.PUSHNUMBER, 90, PCD.SETCAMERATOTEXTURE];

// [MGOOOOOO] The player faces both screens: the wall's on the left, a pillar's side, and the 3D floor's on the right.
export function buildCameraSlabWad() {
  const m = new UdmfMap();
  const room = m.room(0, 0, 512, 512, ROOM, () => ({ side: WALLS }));
  m.thing({ x: 256, y: 64, angle: 90, type: 1 });
  m.block(80, 224, 208, 288, { ...ROOM, heightfloor: 96 }, room, () => ({ ...STEPS, texturebottom: "WALLCAM" }), () => STEPS);
  m.block(304, 224, 432, 288, { ...ROOM, id: SLAB }, room, () => STEPS, () => STEPS);
  m.room(1024, 0, 1088, 64, { ...ROOM, heightceiling: 96 }, (edge) => ({ side: { texturemiddle: "SLABCAM" }, line: edge === "south" ? { special: SPECIAL.Sector_Set3DFloor, arg0: SLAB, arg1: 1, arg2: 0, arg3: 255 } : {} }));
  m.room(2048, 0, 2560, 512, { ...ROOM, heightceiling: 256, lightlevel: 255, id: WATCHED }, () => ({ side: { texturemiddle: "COMPBLUE" } }));
  m.thing({ x: 2112, y: 256, height: 64, angle: 0, type: THING.MapSpot, id: CAMERA });
  const behavior = acsScripts([{ code: [...screenOn(0), ...screenOn(1), PCD.TERMINATE], open: true, number: 1 },
    { code: [...callSpecial(SPECIAL.Light_ChangeToValue, [WATCHED, 48]), PCD.TERMINATE], open: false, number: DARKER }], ["WALLCAM", "SLABCAM"]);
  return wad([{ name: "ANIMDEFS", data: "cameratexture WALLCAM 128 96\ncameratexture SLABCAM 128 96\n" }, ...mapLumps("MAP01", m, { behavior })]);
}

// [MGOOOOOO] Where each screen lies in the picture, and how far a 16-pixel block of it must go when the room it shows darkens.
export const SCREENS = { "the wall's screen": [0.12, 0.35, 0.42, 0.6], "the 3D floor's screen": [0.58, 0.35, 0.88, 0.6] };
export const DARKENS = 20;

// [MGOOOOOO] The verdict from how far each screen went.
export function judgeCameraSlab(label, moved) {
  const lines = Object.entries(moved).filter(([, by]) => !(by >= DARKENS)).map(([name, by]) => `FAIL ${label}: ${name} kept its old picture (${by === null ? "no capture" : by.toFixed(1)}, needs ${DARKENS})`);
  return { line: lines.length ? lines.join("\n") : `PASS ${label}: both screens followed the room they show`, failed: lines.length };
}

export async function judgeLaunch(c, inst, label) {
  const outDir = tempDir("cameraslab-");
  const shot = async (name) => { const file = await captureVulkan(c, path.join(outDir, `${name}.png`)); return file ? decodePNG(file) : null; };
  await cap.waitTics(c, 35);
  const before = await shot("lit");
  await cap.send(c, `puke ${DARKER}`);
  await cap.waitTics(c, 20);
  const after = await shot("dark");
  const moved = Object.fromEntries(Object.entries(SCREENS).map(([name, box]) => [name, before && after ? boxDiffMax(before, after, box) : null]));
  if (process.env.ZX_CHANGES_LOG) console.log(JSON.stringify(moved), outDir);
  return judgeCameraSlab(label, moved);
}

runScenarioIfMain(import.meta.url, () => ({ name: "cameraslab", wad: buildCameraSlabWad(), maps: ["MAP01"], sides: [{ name: "vk" }], judgeLaunch }), compareEachLaunch);
