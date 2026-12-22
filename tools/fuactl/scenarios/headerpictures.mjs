// [Doruk-Aksoy] The menu tab bar drawn from FUAHEADR pictures (features/global-header): exit 0 when the bar picture replaces its gradient, the pills draw their
// three slices, a tab picture replaces its label and grows the bar to fit, and the menu below clears it.
//
// usage:  node scenarios/headerpictures.mjs [port]
import fs from "node:fs";
import os from "node:os";
import path from "node:path";
import { UdmfMap, wad, mapLumps } from "../src/udmf.mjs";
import { runScenarioIfMain, compareEachLaunch } from "../src/template.mjs";
import { readMenu } from "../src/ui.mjs";
import { encodePNG } from "../src/pngcore.mjs";
import { pixelOf, rowsMatching, MENU_ROWS } from "./headerstyle.mjs";
import * as cap from "../src/capture.mjs";

const solid = (w, h, rgb) => { const px = Buffer.alloc(w * h * 3); for (let i = 0; i < w * h; i++) px.set(rgb, i * 3); return px; };

// [Doruk-Aksoy] Each picture a colour nothing else on the bar draws, so its pixels are its own.
export const PICTURES = [
  { name: "ZXBAR", w: 8, h: 8, rgb: [0, 200, 0] },
  { name: "ZXCAP", w: 4, h: 16, rgb: [255, 0, 255] },
  { name: "ZXMID", w: 8, h: 16, rgb: [0, 0, 255] },
  { name: "ZXHOME", w: 40, h: 24, rgb: [255, 255, 0] },
];

export const STYLE = [
  "bar { picture ZXBAR stretch }",
  "pill normal { left ZXCAP middle ZXMID right ZXCAP }",
  "tab mainmenu { picture ZXHOME }",
].join("\n");

const near = (want) => ([r, g, b]) => Math.abs(r - want[0]) < 40 && Math.abs(g - want[1]) < 40 && Math.abs(b - want[2]) < 40;
export const isBar = near(PICTURES[0].rgb);
export const isCap = near(PICTURES[1].rgb);
export const isMiddle = near(PICTURES[2].rgb);
export const isHome = near(PICTURES[3].rgb);

// [Doruk-Aksoy] A 24-tall tab picture grows the shipped bar (0.068 of the frame) past 0.09 of it at zoom 125.
export const MIN_BAR_FRACTION = 0.09;
// [Doruk-Aksoy] At least this many pixels of each picture on the bar, a few rows of the smallest at 720 lines.
export const MIN_PIXELS = 40;

export function buildHeaderPicturesWad() {
  const m = new UdmfMap();
  m.room(0, 0, 512, 256, { heightfloor: 0, heightceiling: 128, texturefloor: "FLOOR4_8", textureceiling: "CEIL3_5",
    lightlevel: 192 }, () => ({ side: { texturemiddle: "STARTAN2" } }));
  m.thing({ x: 64, y: 128, angle: 0, type: 1 });
  return wad([...mapLumps("MAP01", m), ...PICTURES.map((p) => ({ name: p.name, data: encodePNG(p.w, p.h, solid(p.w, p.h, p.rgb)) })),
    { name: "FUAHEADR", data: STYLE }]);
}

// [Doruk-Aksoy] How many pixels in the top `rows` rows of a decoded frame match.
export function countMatching(img, match, rows) {
  let n = 0;
  for (let y = 0; y < Math.min(rows, img.h); y++) for (let x = 0; x < img.w; x++) if (match(pixelOf(img, x, y))) n++;
  return n;
}

// [Doruk-Aksoy] The verdict from the texts over the Options menu, the bar's rows at the frame's left edge, each picture's pixels on it and the frame's height.
export function judgeHeaderPicturesFrom(label, { texts, barRows, height, counts }) {
  const faults = [];
  const at = (t) => texts.find((x) => x.text.trim() === t);

  if (barRows < MIN_BAR_FRACTION * height) faults.push(`the bar picture covers ${barRows} rows of ${height}, not a bar grown to its tab picture`);
  for (const [name, n] of Object.entries(counts)) if (n < MIN_PIXELS) faults.push(`${name} drew ${n} pixels on the bar`);
  if (at("Main Menu")) faults.push('"Main Menu" was drawn over its picture');
  if (!at("Play Online!")) faults.push('no "Play Online!" label');
  for (const row of MENU_ROWS) {
    const r = at(row);
    if (!r) faults.push(`no "${row}" row`);
    else if (r.y < barRows) faults.push(`the menu draws under the bar ("${row}" at ${r.y})`);
  }

  return { line: `${faults.length ? "FAIL" : "PASS"} ${label}: ${faults.length ? faults.join("; ") : `bar picture ${barRows} rows of ${height}, slices and tab picture drawn, menu below it`}`, failed: faults.length ? 1 : 0 };
}

export async function judgeHeaderPictures(c, inst, label) {
  const { captureVulkan } = await import("../src/shot.mjs");
  const { decodePNG } = await import("../src/pngcore.mjs");

  await cap.exec(c, "openmenu OptionsMenu", { quietMs: 400 });
  const { texts } = await readMenu(c);

  const outDir = fs.mkdtempSync(path.join(os.tmpdir(), "headerpictures-"));
  const shot = await captureVulkan(c, path.join(outDir, "menu.png"));
  if (!shot) return { line: `FAIL ${label}: no frame captured`, failed: 1 };
  const img = decodePNG(shot);
  fs.rmSync(outDir, { recursive: true, force: true });
  await cap.exec(c, "closemenu");

  const barRows = rowsMatching(img, isBar);
  const counts = { ZXCAP: countMatching(img, isCap, barRows), ZXMID: countMatching(img, isMiddle, barRows), ZXHOME: countMatching(img, isHome, barRows) };
  return judgeHeaderPicturesFrom(label, { texts, barRows, height: img.h, counts });
}

runScenarioIfMain(import.meta.url, () => ({ name: "headerpictures", wad: buildHeaderPicturesWad(), maps: ["MAP01"],
  sides: [{ name: "vk" }], judgeLaunch: judgeHeaderPictures }), compareEachLaunch);
