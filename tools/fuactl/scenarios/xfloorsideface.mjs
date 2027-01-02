// [MGOOOOOO] 3D floors whose side faces take the control line's texture, that line then changed by SetLineTexture, Line_SetTextureOffset and Scroll_Texture_Both: exit 0 when the faces in view show each change as fua_mesh_rebuild draws them.
//
// usage:  node scenarios/xfloorsideface.mjs [port]
import path from "node:path";
import { UdmfMap, wad, mapLumps } from "../src/udmf.mjs";
import { runScenarioIfMain, compareEachLaunch } from "../src/template.mjs";
import { SPECIAL } from "../src/doomnums.mjs";
import { acsScripts, callSpecial, PCD } from "../src/acs.mjs";
import { captureVulkan } from "../src/shot.mjs";
import { decodePNG, boxDiffMax } from "../src/pngcore.mjs";
import { tempDir } from "../src/tempdir.mjs";
import * as cap from "../src/capture.mjs";

const ROOM = { heightfloor: 0, heightceiling: 256, texturefloor: "FLOOR4_8", textureceiling: "CEIL3_5", lightlevel: 208 };
const FRAC = 65536;
// [MGOOOOOO] Scroll_Texture_Both and Line_SetTextureOffset's middle part, from the action special table.
const SCROLL_TEXTURE_BOTH = 221, LINE_SETTEXTUREOFFSET = 53, MIDDLE = 2;
const TARGET_BASE = 10, LINE_BASE = 40, SCRIPT_BASE = 2;

// [MGOOOOOO] The bays in the order they are changed, each with the words its closed script runs on the control line of that id, and the side texture its slab starts with.
export const BAYS = [
  { name: "SetLineTexture", texture: "REDWALL", words: (id) => [PCD.PUSHNUMBER, id, PCD.PUSHNUMBER, 0, PCD.PUSHNUMBER, 1, PCD.PUSHNUMBER, 0, PCD.SETLINETEXTURE] },
  { name: "Line_SetTextureOffset", texture: "MARBFACE", words: (id) => callSpecial(LINE_SETTEXTUREOFFSET, [id, 40 * FRAC, 0, 0, MIDDLE]) },
  { name: "Scroll_Texture_Both", texture: "COMPUTE2", words: (id) => callSpecial(SCROLL_TEXTURE_BOTH, [id, 0, 0, 0, 64]) },
];
// [MGOOOOOO] What SetLineTexture puts on its control line.
export const NEW_TEXTURE = "COMPBLUE";
// [MGOOOOOO] The largest 16-pixel block's mean difference that still counts as the same picture, and the least one that shows a change was there to see.
export const SAME = 3, CHANGED = 8;
export const PICTURE_BOX = [0, 0.1, 1, 0.88];
export const VANTAGE = { x: 416, y: 160, z: 0, angle: 90, pitch: 0 };

// [MGOOOOOO] A room with one block per bay in a row north of the player, a solid 3D slab from 32 to 96 in each, its control sector a closed room far off whose south wall is the control line.
export function buildXFloorSideFaceWad() {
  const m = new UdmfMap();
  const room = m.room(0, 0, 832, 896, ROOM, () => ({ side: { texturemiddle: "STARTAN2" } }));
  BAYS.forEach((bay, i) => {
    const x = 64 + i * 256;
    m.block(x, 576, x + 192, 704, { ...ROOM, id: TARGET_BASE + i }, room);
    const cx = 3000 + i * 400;
    m.room(cx, 3000, cx + 64, 3064, { ...ROOM, heightfloor: 32, heightceiling: 96, texturefloor: "FLAT14", textureceiling: "FLAT14" }, (edge) => ({
      side: { texturemiddle: bay.texture },
      line: edge === "south" ? { id: LINE_BASE + i, special: SPECIAL.Sector_Set3DFloor, arg0: TARGET_BASE + i, arg1: 1, arg2: 0, arg3: 255 } : {},
    }));
  });
  m.thing({ x: VANTAGE.x, y: VANTAGE.y, angle: 90, type: 1 });
  const scripts = BAYS.map((bay, i) => ({ code: [...bay.words(LINE_BASE + i), PCD.TERMINATE], open: false, number: SCRIPT_BASE + i }));
  return wad(mapLumps("MAP01", m, { behavior: acsScripts(scripts, [NEW_TEXTURE]) }));
}

// [MGOOOOOO] The verdict: each bay's change seen once the mesh was baked again, and the picture before that bake the same as after it.
export function judgeXFloorSideFace(label, rows) {
  const lines = [];
  let failed = 0;
  for (const { name, shown, stale } of rows) {
    if (shown === null || stale === null) { lines.push(`FAIL ${label}: ${name}: no capture`); failed++; }
    else if (!(shown >= CHANGED)) { lines.push(`FAIL ${label}: ${name}: the change shows nowhere even baked again (${shown.toFixed(1)}), so the test proves nothing`); failed++; }
    else if (!(stale <= SAME)) { lines.push(`FAIL ${label}: ${name}: the slab's face kept its old look, ${stale.toFixed(1)} off the picture baked again`); failed++; }
    else lines.push(`PASS ${label}: ${name}: the slab's face followed its control line (${stale.toFixed(1)} off the picture baked again, which moved ${shown.toFixed(1)})`);
  }
  return { line: lines.join("\n"), failed };
}

export async function judgeLaunch(c, inst, label) {
  await c.rpc("player.setpos", VANTAGE);
  await cap.sleep(800);
  const outDir = tempDir("xfloorsideface-");
  const shot = async (name) => { const file = await captureVulkan(c, path.join(outDir, `${name}.png`)); return file ? decodePNG(file) : null; };
  const rows = [];
  for (let i = 0; i < BAYS.length; i++) {
    await cap.exec(c, "fua_mesh_rebuild", cap.SLOW_COMMAND);
    await cap.sleep(300);
    const before = await shot(`${i}-before`);
    await cap.exec(c, `puke ${SCRIPT_BASE + i}`);
    await cap.waitTics(c, 20);
    await c.rpc("sim.pause", {}).catch(() => {});
    await cap.sleep(300);
    const after = await shot(`${i}-after`);
    await cap.exec(c, "fua_mesh_rebuild", cap.SLOW_COMMAND);
    await cap.sleep(300);
    const rebaked = await shot(`${i}-rebaked`);
    await c.rpc("sim.resume", {}).catch(() => {});
    rows.push({ name: BAYS[i].name, shown: before && rebaked ? boxDiffMax(before, rebaked, PICTURE_BOX) : null, stale: after && rebaked ? boxDiffMax(after, rebaked, PICTURE_BOX) : null });
  }
  return judgeXFloorSideFace(label, rows);
}

runScenarioIfMain(import.meta.url, () => ({ name: "xfloorsideface", wad: buildXFloorSideFaceWad(), maps: ["MAP01"], sides: [{ name: "vk" }], judgeLaunch }), compareEachLaunch);
