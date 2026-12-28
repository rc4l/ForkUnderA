// [Doruk-Aksoy] EE plane (MAP01) and horizon (MAP02) portals on a yard's floor and ceiling and copied to its north wall: exit 0 when each box shows its origin sector's plane, as HWEEHorizonPortal means to draw it, rather than the yard's own flats and wall, and the yard draws the same after a save loads.
// [Doruk-Aksoy] Judged by the origin flats' colours, not against UZDoom, whose hardware renderer never draws the portal it makes (black) and whose software renderer draws the yard's own flats.
//
// usage:  node scenarios/eeplanes.mjs [port]
import fs from "node:fs";
import os from "node:os";
import path from "node:path";
import { UdmfMap, wad, mapLumps, pk3 } from "../src/udmf.mjs";
import { runScenarioIfMain, compareEachLaunch } from "../src/template.mjs";
import { SPECIAL } from "../src/doomnums.mjs";
import { decodePNG, boxDiff, boxStats } from "../src/pngcore.mjs";
import { moveTo, captureVulkan } from "../src/shot.mjs";
import * as cap from "../src/capture.mjs";

// [Doruk-Aksoy] The yard's tag, which the origin's setup line and the wall's copy line name.
export const TAG = 80;
// [Doruk-Aksoy] Sector_SetPortal's types for an EE plane and an EE horizon portal.
export const PLANE = 3;
export const HORIZON = 4;
const YARD = { heightfloor: 0, heightceiling: 256, texturefloor: "FLOOR4_8", textureceiling: "CEIL3_5", lightlevel: 192, id: TAG };
const WALL = () => ({ side: { texturemiddle: "STARTAN2" } });
// [Doruk-Aksoy] A plane portal draws the origin's planes their heights' distance from the eye, a horizon portal where they stand, its sky ceiling as sky.
export const ORIGINS = {
  [PLANE]: { heightfloor: 48, heightceiling: 96, texturefloor: "GRASS1", textureceiling: "FLAT14", lightlevel: 255 },
  [HORIZON]: { heightfloor: -64, heightceiling: 320, texturefloor: "GRASS1", textureceiling: "F_SKY1", lightlevel: 160 },
};

export function buildEEPlaneMap(type) {
  const m = new UdmfMap();
  m.room(0, 0, 1024, 1024, YARD, (e) => (e === "north"
    ? { ...WALL(), line: { special: SPECIAL.Sector_SetPortal, arg0: 0, arg1: 5, arg2: 0, arg3: TAG } } : WALL()));
  // [Doruk-Aksoy] The setup line's front sector is the portal's origin, on both the yard's planes (arg 2 = 2).
  m.room(4000, 0, 4256, 256, ORIGINS[type], (e) => (e === "west"
    ? { side: { texturemiddle: "BRICK1" }, line: { special: SPECIAL.Sector_SetPortal, arg0: TAG, arg1: type, arg2: 2 } } : { side: { texturemiddle: "BRICK1" } }));
  m.thing({ x: 512, y: 96, angle: 90, type: 1 });
  return m;
}

export function buildEEPlanesWad() {
  return pk3([
    { name: "maps/MAP01.wad", data: wad(mapLumps("MAP01", buildEEPlaneMap(PLANE))) },
    { name: "maps/MAP02.wad", data: wad(mapLumps("MAP02", buildEEPlaneMap(HORIZON))) },
  ]);
}

// [Doruk-Aksoy] At the yard's south end facing north: up at the ceiling, down at the floor, and level at the copied wall.
export const VANTAGES = {
  up: { x: 512, y: 96, z: 0, angle: 90, pitch: -35 },
  down: { x: 512, y: 96, z: 0, angle: 90, pitch: 35 },
  wall: { x: 512, y: 96, z: 0, angle: 90, pitch: 0 },
};
// [Doruk-Aksoy] Each box clear of the yard's side walls, and the floor's left of the weapon.
const CEILING_BOX = [0.2, 0.08, 0.8, 0.45];
const FLOOR_BOX = [0.05, 0.55, 0.38, 0.92];
const WALL_ABOVE = [0.3, 0.2, 0.7, 0.42];
const WALL_BELOW = [0.3, 0.6, 0.4, 0.8];
// [Doruk-Aksoy] What each box must show: the origin's ceiling above the eye and its floor below, on the yard's planes and on the copied wall alike.
export const EXPECT = {
  MAP01: [["up", "ceiling", CEILING_BOX, "flat14"], ["down", "floor", FLOOR_BOX, "grass"], ["wall", "above", WALL_ABOVE, "flat14"], ["wall", "below", WALL_BELOW, "grass"]],
  MAP02: [["up", "ceiling", CEILING_BOX, "sky"], ["down", "floor", FLOOR_BOX, "grass"], ["wall", "above", WALL_ABOVE, "sky"], ["wall", "below", WALL_BELOW, "grass"]],
};
// [Doruk-Aksoy] Freedoom's colours on the 0-255 scale: FLAT14 deep blue, GRASS1 green over red and blue, SKY1 orange; the yard's grey flats and beige STARTAN2 are none of them.
export const LOOKS = {
  flat14: ({ r, g, b }) => b > 30 && b > 2 * Math.max(r, g),
  grass: ({ r, g, b }) => g > 15 && g >= r && g > 1.3 * b,
  sky: ({ r, g, b }) => r > 20 && r > 1.2 * g && r > 2 * b,
};
// [Doruk-Aksoy] The most the wall may change by through a save, as skyboxwallsave holds its wall.
export const SAME = 0.5;

// [Doruk-Aksoy] One box's verdict from its mean colour.
export function judgeBox(label, name, look, stats) {
  if (!stats) return { line: `FAIL ${label} ${name}: no picture`, failed: 1 };
  const rgb = `rgb ${[stats.r, stats.g, stats.b].map((v) => v.toFixed(0)).join(",")}`;
  return LOOKS[look](stats) ? { line: `PASS ${label} ${name}: shows ${look} (${rgb})`, failed: 0 }
    : { line: `FAIL ${label} ${name}: not ${look} (${rgb})`, failed: 1 };
}

// [Doruk-Aksoy] The wall before against after a save and load.
export function judgeKept(label, kept) {
  if (kept === null) return { line: `FAIL ${label} save: a picture of the wall was not taken`, failed: 1 };
  return kept < SAME ? { line: `PASS ${label} save: the yard draws the same after the save loads (${kept.toFixed(3)})`, failed: 0 }
    : { line: `FAIL ${label} save: the yard draws differently after the save loads (${kept.toFixed(3)})`, failed: 1 };
}

const exec = (c, text) => cap.exec(c, text, { quietMs: 300 });

export async function judgeLaunch(c, inst, label) {
  const map = label.split(" ")[0];
  const dir = path.join(os.tmpdir(), "fuactl-eeplanes");
  fs.mkdirSync(dir, { recursive: true });
  const shot = async (vantage, tag = vantage) => {
    await moveTo(c, VANTAGES[vantage]);
    const f = await captureVulkan(c, path.join(dir, `${label.replace(/\W+/g, "_")}_${tag}.png`).split(path.sep).join("/"));
    return f ? decodePNG(f) : null;
  };
  const shots = {};
  for (const v of Object.keys(VANTAGES)) shots[v] = await shot(v);
  const results = EXPECT[map].map(([v, name, box, look]) => judgeBox(label, name, look, shots[v] ? boxStats(shots[v], box) : null));
  await exec(c, "save fuactl_eeplanes.zds");
  await exec(c, "load fuactl_eeplanes.zds");
  await cap.waitInLevel(c, undefined, { pressThrough: true });
  await cap.waitTics(c, 5);
  const after = await shot("wall", "wall_after");
  results.push(judgeKept(label, shots.wall && after ? boxDiff(shots.wall, after, [0, 0.1, 1, 0.9], 1) : null));
  return { line: results.map((r) => r.line).join("\n"), failed: results.reduce((n, r) => n + r.failed, 0) };
}

runScenarioIfMain(import.meta.url, () => ({ name: "eeplanes", wad: buildEEPlanesWad(), maps: ["MAP01", "MAP02"],
  sides: [{ name: "vk", launchCvars: { show_messages: 0 } }], judgeLaunch }), compareEachLaunch);
