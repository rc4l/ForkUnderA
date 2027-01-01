// [Doruk-Aksoy] The automap through linked portals, UZDoom against ours: exit 0 when the room past a window is laid beside the player's, not where the map has it, the one over a linked ceiling under the player's own, and each from the others.
//
// usage:  node scenarios/linkedautomap.mjs [port]
import path from "node:path";
import { wad, mapLumps } from "../src/udmf.mjs";
import { compareEachLaunch, runScenarioIfMain } from "../src/template.mjs";
import { uzdoomVantageFrames } from "../src/uzdoomvantage.mjs";
import { captureVulkan } from "../src/shot.mjs";
import { decodePNG, px } from "../src/pngcore.mjs";
import { tempDir } from "../src/tempdir.mjs";
import * as cap from "../src/capture.mjs";
import { buildLinkedViewMap, DX, PLANE_Z, SIDE_Y } from "./linkedview.mjs";

// [Doruk-Aksoy] linkedview's rooms with its lights rather than its pillars, every line known from the start.
export function buildLinkedAutomapMap() {
  const m = buildLinkedViewMap({ lightlevel: 192, dark: true });
  for (const line of m.lines) line.mapped = true;
  return m;
}
export const buildLinkedAutomapWad = () => wad(mapLumps("MAP01", buildLinkedAutomapMap()));

export const VANTAGES = [
  { name: "lower", at: { x: 128, y: 128, z: 0, angle: 90, pitch: 0 } },
  { name: "upper", at: { x: DX + 128, y: 128, z: PLANE_Z, angle: 90, pitch: 0 } },
  { name: "beside", at: { x: DX + 320, y: SIDE_Y + 300, z: 0, angle: 190, pitch: 0 } },
];
const LOOK = { am_colorset: 0, am_customcolors: 1, am_drawmapback: 0, am_rotate: 0, am_overlay: 0, am_showsecrets: 0, am_showmonsters: 0, am_showitems: 0, am_showtime: 0, am_showtotaltime: 0, am_showthingsprites: 0 };
const SIZE = [1280, 720], UZDOOM = { name: "uz", cvars: LOOK, commands: ["togglemap"] };
export const SIDES = [{ name: "vk", launchCvars: { show_messages: 0, con_notifytime: 0 } }];

// [Doruk-Aksoy] The points of a picture's map that aren't its background, above the status bar and the map's name.
export const MAP_BOTTOM = 560, UNLIKE = 24;
export function linesOf(img) {
  const ground = px(img, img.w - 5, 5), points = [];
  for (let y = 5; y < MAP_BOTTOM; y++) for (let x = 5; x < img.w - 5; x++) if (px(img, x, y).reduce((n, v, i) => n + Math.abs(v - ground[i]), 0) > UNLIKE) points.push([x, y]);
  return points;
}

// [Doruk-Aksoy] Whether each pixel is within NEAR of one of the points, and how much of some points it holds for once they are moved down by dy.
export const NEAR = 2;
const key = (x, y) => (y + MOST_RISE + NEAR) * SIZE[0] + x;
export function nearMask(points) {
  const mask = new Uint8Array(SIZE[0] * (SIZE[1] + 2 * (MOST_RISE + NEAR)));
  for (const [x, y] of points) for (let j = -NEAR; j <= NEAR; j++) mask.fill(1, key(x - NEAR, y + j), key(x + NEAR, y + j) + 1);
  return mask;
}
export const shareNear = (points, mask, dy) => points.filter(([x, y]) => mask[key(x, y + dy)]).length / Math.max(points.length, 1);

// [Doruk-Aksoy] Ours stands higher by half the status bar UZDoom's picture has none of, so they are held at the rise that fits best.
export const SHARE = 0.97, MOST_RISE = 80;
export function judgePair(name, ours, theirs) {
  const near = { ours: nearMask(ours), theirs: nearMask(theirs) };
  let best = { ours: 0, theirs: 0 };
  for (let dy = 0; dy <= MOST_RISE; dy++) {
    const at = { ours: shareNear(ours, near.theirs, dy), theirs: shareNear(theirs, near.ours, -dy) };
    if (Math.min(at.ours, at.theirs) > Math.min(best.ours, best.theirs)) best = at;
  }
  return Math.min(best.ours, best.theirs) < SHARE ? [`from ${name}, ${(100 * best.theirs).toFixed(0)}% of UZDoom's lines are drawn and ${(100 * best.ours).toFixed(0)}% of ours are UZDoom's`] : [];
}

export async function judgeLaunch(c, inst, label, { wadPath, iwad } = {}, { frames = uzdoomVantageFrames, take = captureVulkan, read = decodePNG, exec = cap.exec, waitTics = cap.waitTics } = {}) {
  const { files } = frames({ name: "linkedautomap", filePath: wadPath, iwad, map: "MAP01", vantages: VANTAGES, side: UZDOOM, size: SIZE });
  const dir = tempDir("linkedautomap-"), faults = [];
  for (const [name, value] of Object.entries(LOOK)) await exec(c, `${name} ${value}`, { quietMs: 20 });
  await exec(c, "togglemap", { quietMs: 100 });
  for (const { name, at } of VANTAGES) {
    await c.rpc("player.setpos", at);
    await waitTics(c, 10);
    const file = await take(c, path.join(dir, `${name}.png`));
    faults.push(...(file ? judgePair(name, linesOf(read(file)), linesOf(read(files[name]))) : [`no picture from ${name}`]));
  }
  return { line: `${faults.length ? "FAIL" : "PASS"} ${label}: ${faults.join("; ") || `the map from ${VANTAGES.length} linked rooms has UZDoom's lines`}`, failed: faults.length ? 1 : 0 };
}

runScenarioIfMain(import.meta.url, () => ({ name: "linkedautomap", wad: buildLinkedAutomapWad(), maps: ["MAP01"], sides: SIDES, judgeLaunch }), compareEachLaunch);
