// [Doruk-Aksoy] A view rolled by the camera's roll (SetActorRoll on the player): exit 0 when the far wall's foot, a level line square to the view, leans on the
// screen by the roll as UZDoom's UZDoom draws it, and lies level unrolled. The backend's camera had no roll, so Vulkan drew every roll level while UZDoom turned.
//
// usage:  node scenarios/viewroll.mjs
//         node scenarios/viewroll.mjs --uzdoom     UZDoom (FUACTL_UZDOOM): the same wad's lean, the reference
import fs from "node:fs";
import os from "node:os";
import path from "node:path";
import { fileURLToPath } from "node:url";
import { UdmfMap, wad, mapLumps } from "../src/udmf.mjs";
import { acsScripts, ACSF, PCD, SCRIPT, callFunc } from "../src/acs.mjs";
import { runScenarioIfMain, compareEachLaunch } from "../src/template.mjs";
import { resolveEngine } from "../src/launch.mjs";
import { runUzdoom } from "../src/uzdoom.mjs";
import { decodePNG } from "../src/pngcore.mjs";
import { patchColour } from "./acsranges.mjs";
import * as cap from "../src/capture.mjs";
import * as ui from "../src/ui.mjs";

// [Doruk-Aksoy] The roll script 1 gives the player, in degrees, and the lean UZDoom's GL draws it with (its sign the reference's).
export const ROLL = 20;
export const UZDOOM_LEAN = 20;
// [Doruk-Aksoy] How far a measured lean may be from the reference's, in degrees: a pixel's rounding over the two columns.
export const LEAN_TOLERANCE = 1;
const ACS_ANGLE = Math.round((ROLL / 360) * 65536);

export const SCRIPT_ROLL = [...callFunc(ACSF.SetActorRoll, [0, ACS_ANGLE]), PCD.DROP, PCD.TERMINATE];

// [Doruk-Aksoy] A bright room with a dark inner floor the player stands on facing north, so the far wall shows bright over a dark floor.
export function buildViewRollMap() {
  const m = new UdmfMap();
  const room = m.room(-1024, -256, 1024, 1024, { heightfloor: 0, heightceiling: 256, texturefloor: "FLOOR4_8", textureceiling: "CEIL3_5", lightlevel: 255 },
    () => ({ side: { texturemiddle: "STARTAN2" } }));
  m.block(-1000, -232, 1000, 1000, { heightfloor: 0, heightceiling: 256, texturefloor: "FLOOR4_8", textureceiling: "CEIL3_5", lightlevel: 96 }, room, () => ({}));
  m.thing({ x: 0, y: 0, angle: 90, type: 1 });
  return m;
}

export function buildViewRollWad() {
  return wad(mapLumps("MAP01", buildViewRollMap(), { behavior: acsScripts([{ code: SCRIPT_ROLL, type: SCRIPT.CLOSED, number: 1 }], []) }));
}

const luma = ([r, g, b]) => 0.299 * r + 0.587 * g + 0.114 * b;

// [Doruk-Aksoy] The brightness between the far wall's (above the middle) and the dark floor's (near the bottom) in an unrolled picture.
export function wallFloorThreshold(img) {
  return (luma(patchColour(img, [img.w >> 1, (img.h >> 1) - 30])) + luma(patchColour(img, [img.w >> 1, img.h - 20]))) / 2;
}

// [Doruk-Aksoy] The row where column x passes from the bright wall to the dark floor below it, or -1: the first bright run's end.
export function wallFootRow(img, x, threshold) {
  let bright = 0;
  for (let y = Math.round(img.h * 0.1); y < img.h - 3; y++) {
    const isBright = luma(patchColour(img, [x, y])) >= threshold;
    if (isBright) bright++;
    else if (bright >= 3) return y;
    else bright = 0;
  }
  return -1;
}

// [Doruk-Aksoy] How far the wall's foot leans in degrees between columns at 30% and 70% across, positive when its right end is higher, or null.
export function footLean(img, threshold) {
  const xl = Math.round(img.w * 0.3), xr = Math.round(img.w * 0.7);
  const yl = wallFootRow(img, xl, threshold), yr = wallFootRow(img, xr, threshold);
  if (yl < 0 || yr < 0) return null;
  return (Math.atan2(yl - yr, xr - xl) * 180) / Math.PI;
}

// [Doruk-Aksoy] What is wrong with an engine's two pictures: the unrolled one level, the rolled one leaning as UZDoom's does.
export function judgeLeans(level, rolled, want = UZDOOM_LEAN) {
  const faults = [];
  if (level === null) faults.push("the unrolled picture shows no wall foot");
  else if (Math.abs(level) > LEAN_TOLERANCE) faults.push(`the unrolled wall leans ${level.toFixed(1)} degrees`);
  if (rolled === null) faults.push("the rolled picture shows no wall foot");
  else if (Math.abs(rolled - want) > LEAN_TOLERANCE) faults.push(`the rolled wall leans ${rolled.toFixed(1)} degrees, not UZDoom's ${want}`);
  return faults;
}

// [Doruk-Aksoy] No weapon, crosshair or status bar over the picture.
export const VIEW = ["r_drawplayersprites 0", "crosshair 0", "screenblocks 12"];

export async function judgeLaunch(c, inst, label) {
  await cap.waitTics(c, 10);
  for (const line of VIEW) await cap.exec(c, line);
  await cap.waitTics(c, 5);
  const level = decodePNG((await ui.screenshot(c, resolveEngine(), ui.shotName("viewroll-level", label))).path);
  await cap.exec(c, "puke 1", { quietMs: 100 });
  await cap.waitTics(c, 5);
  const rolled = decodePNG((await ui.screenshot(c, resolveEngine(), ui.shotName("viewroll-rolled", label))).path);
  const threshold = wallFloorThreshold(level);
  const leans = [footLean(level, threshold), footLean(rolled, threshold)];
  const faults = judgeLeans(...leans);
  const got = leans.map((v) => (v === null ? "none" : v.toFixed(1))).join(" and ");
  return { line: faults.length ? `FAIL ${label}: ${faults.join("; ")}` : `PASS ${label}: the wall's foot leans ${got} degrees, as UZDoom's GL draws a ${ROLL} degree roll`, failed: faults.length ? 1 : 0 };
}

export const SIDES = [{ name: "vk" }];

// [Doruk-Aksoy] Every PNG under dir, oldest first.
export function pngsOldestFirst(dir) {
  return fs.readdirSync(dir, { withFileTypes: true, recursive: true }).filter((e) => e.isFile() && e.name.endsWith(".png"))
    .map((e) => path.join(e.parentPath ?? e.path, e.name)).sort((a, b) => fs.statSync(a).mtimeMs - fs.statSync(b).mtimeMs);
}

export const UZDOOM_CHAIN = `wait 35;${VIEW.join(";")};wait 5;screenshot;wait 5;puke 1;wait 5;screenshot;wait 35;quit`;

if (process.argv.includes("--uzdoom") && process.argv[1] && path.resolve(process.argv[1]) === fileURLToPath(import.meta.url)) {
  const dir = fs.mkdtempSync(path.join(os.tmpdir(), "viewroll-uzdoom-"));
  const file = path.join(dir, "viewroll.wad");
  fs.writeFileSync(file, buildViewRollWad());
  runUzdoom({ pk3: file, map: "MAP01", chain: UZDOOM_CHAIN, dir, backend: "gl" });
  const shots = pngsOldestFirst(dir);
  if (shots.length < 2) {
    console.log(`FAIL UZDoom: ${shots.length} pictures, not 2 (${dir})`);
    process.exit(1);
  }
  const [level, rolled] = shots.slice(-2).map((f) => decodePNG(f));
  const threshold = wallFloorThreshold(level);
  const leans = [footLean(level, threshold), footLean(rolled, threshold)];
  console.log(`UZDoom GL: the wall's foot leans ${leans.map((v) => (v === null ? "none" : v.toFixed(2))).join(" unrolled and ")} rolled (${dir})`);
  const faults = judgeLeans(...leans);
  console.log(faults.length ? `FAIL UZDoom: ${faults.join("; ")}` : "PASS UZDoom");
  process.exit(faults.length ? 1 : 0);
} else {
  runScenarioIfMain(import.meta.url, () => ({ name: "viewroll", wad: buildViewRollWad(), maps: ["MAP01"], sides: SIDES, judgeLaunch }), compareEachLaunch);
}
