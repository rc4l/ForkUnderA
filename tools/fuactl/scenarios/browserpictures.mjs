// [Doruk-Aksoy] The online menu drawn from a FUABROWS lump's pictures (features/menu-style): exit 0 when the backdrop, the bordered panel, the borrowed tab picture, the
// title and the cursor are drawn, a reworded tab shows its words, and a picture and a sound that do not exist are reported.
//
// usage:  node scenarios/browserpictures.mjs [port]
import path from "node:path";
import { UdmfMap, wad, mapLumps } from "../src/udmf.mjs";
import { runScenarioIfMain, compareEachLaunch } from "../src/template.mjs";
import { readMenu, clickLabel } from "../src/ui.mjs";
import { readEngineLog } from "../src/netplay.mjs";
import { encodePNG } from "../src/pngcore.mjs";
import { countMatching } from "./headerpictures.mjs";
import { pixelOf } from "./headerstyle.mjs";
import { tempDir } from "../src/tempdir.mjs";
import * as cap from "../src/capture.mjs";

// [Doruk-Aksoy] A picture whose outer `edge` pixels are one colour and whose middle is another.
export function framed(w, h, edge, rgb, middle = rgb) {
  const px = Buffer.alloc(w * h * 3);
  for (let y = 0; y < h; y++) for (let x = 0; x < w; x++) px.set(x < edge || y < edge || x >= w - edge || y >= h - edge ? rgb : middle, (y * w + x) * 3);
  return { w, h, px };
}

// [Doruk-Aksoy] Each a colour nothing else in the menu draws, so its pixels are its own.
export const COLOURS = { backdrop: [0, 200, 200], edge: [255, 0, 255], middle: [0, 0, 160], tab: [0, 160, 0], title: [255, 255, 0], cursor: [255, 110, 0] };
export const PICTURES = {
  ZXBACK: framed(32, 20, 0, COLOURS.backdrop),
  ZXPANEL: framed(24, 24, 8, COLOURS.edge, COLOURS.middle),
  ZXTAB: framed(16, 8, 0, COLOURS.tab),
  ZXTITLE: framed(60, 12, 0, COLOURS.title),
  ZXCURS: framed(9, 9, 0, COLOURS.cursor),
};

export const WORDS = "Find a game";
export const STYLE = [
  "backdrop ZXBACK",
  "title ZXTITLE",
  "panel main { picture ZXPANEL border 8 }",
  "tab normal { picture ZXTAB }",
  "cursor { glow picture ZXCURS }",
  `label { multiplayer "${WORDS}" }`,
  "refresh normal { picture ZXNONE }",
  'sound { move "zx/none" }',
].join("\n");

export const near = (want, by = 30) => (px) => px.every((v, i) => Math.abs(v - want[i]) < by);

// [Doruk-Aksoy] A handful of pixels at least of each small picture, and the panel's edge no thicker than twice the 8 units it is drawn at, where a stretched one would be a third of the panel.
export const MIN_PIXELS = 60;
export const PANEL_EDGE = 8 / 400;

// [Doruk-Aksoy] The length of the first run of matching pixels along the frame's middle row, from its left end.
export function firstRun(img, match, y = Math.round(img.h / 2)) {
  let x = 0;
  while (x < img.w && !match(pixelOf(img, x, y))) x++;
  const from = x;
  while (x < img.w && match(pixelOf(img, x, y))) x++;
  return x - from;
}

export function judgeBrowserPicturesFrom(label, { counts, edge, height, texts, log }) {
  const faults = [];
  for (const [name, n] of Object.entries(counts)) if (n < MIN_PIXELS) faults.push(`the ${name} picture drew ${n} pixels`);
  if (edge < 1 || edge > 2 * PANEL_EDGE * height) faults.push(`the panel's edge is ${edge} pixels thick of ${height}, not its own ${Math.round(PANEL_EDGE * height)}`);
  if (!texts.some((t) => t.text.trim() === WORDS)) faults.push(`no "${WORDS}" tab`);
  if (texts.some((t) => t.text.trim() === "MULTIPLAYER")) faults.push('the "MULTIPLAYER" tab kept its shipped words');
  if (!/FUABROWS: no picture named 'ZXNONE'; it is not drawn/.test(log)) faults.push("the missing picture was not reported");
  if (!/FUABROWS: no sound named 'zx\/none'; using 'menu\/cursor'/.test(log)) faults.push("the missing sound was not reported");
  return { line: `${faults.length ? "FAIL" : "PASS"} ${label}: ${faults.length ? faults.join("; ") : `${Object.keys(counts).join(", ")} drawn, the panel's edge ${edge} pixels of ${height}, the tab reworded, both missing names reported`}`, failed: faults.length ? 1 : 0 };
}

export function buildBrowserPicturesWad(style = STYLE, pictures = PICTURES) {
  const m = new UdmfMap();
  m.room(0, 0, 512, 256, { heightfloor: 0, heightceiling: 128, texturefloor: "FLOOR4_8", textureceiling: "CEIL3_5",
    lightlevel: 192 }, () => ({ side: { texturemiddle: "STARTAN2" } }));
  m.thing({ x: 64, y: 128, angle: 0, type: 1 });
  return wad([...mapLumps("MAP01", m), ...Object.entries(pictures).map(([name, p]) => ({ name, data: encodePNG(p.w, p.h, p.px) })), { name: "FUABROWS", data: style }]);
}

export async function judgeBrowserPictures(c, inst, label) {
  const { captureVulkan } = await import("../src/shot.mjs");
  const { decodePNG } = await import("../src/pngcore.mjs");

  // [Doruk-Aksoy] A click puts the cursor on the tab, whichever tab the menu opened on.
  await cap.exec(c, "openmenu fua_PlayOnline", { quietMs: 600 });
  await clickLabel(c, WORDS).catch(() => {});
  await cap.sleep(600);
  const { texts } = await readMenu(c);
  const shot = await captureVulkan(c, path.join(tempDir("browserpictures-"), "menu.png"));
  await cap.exec(c, "closemenu");
  if (!shot) return { line: `FAIL ${label}: no frame captured`, failed: 1 };

  const img = decodePNG(shot);
  const count = (rgb) => countMatching(img, near(rgb), img.h);
  return judgeBrowserPicturesFrom(label, { edge: firstRun(img, near(COLOURS.edge)), height: img.h, texts, log: readEngineLog(inst),
    counts: { backdrop: count(COLOURS.backdrop), panel: count(COLOURS.middle), tab: count(COLOURS.tab), title: count(COLOURS.title), cursor: count(COLOURS.cursor) } });
}

runScenarioIfMain(import.meta.url, () => ({ name: "browserpictures", wad: buildBrowserPicturesWad(), maps: ["MAP01"],
  sides: [{ name: "vk" }], judgeLaunch: judgeBrowserPictures }), compareEachLaunch);
