// [Doruk-Aksoy] The server list in the layouts a FUABROWS lump picks (features/menu-style): exit 0 when stacked puts the details under a full-width list with rows of the
// lump's height, and classic draws no panels, the rows in BigFont and the main menu's cursor.
//
// usage:  node scenarios/browserlayouts.mjs
import path from "node:path";
import { runScenarioIfMain, compareNetplay } from "../src/template.mjs";
import { framed, near, buildBrowserPicturesWad } from "./browserpictures.mjs";
import { pixelOf } from "./headerstyle.mjs";
import { countMatching } from "./headerpictures.mjs";
import { openLanBrowser } from "./browsericons.mjs";
import { tempDir } from "../src/tempdir.mjs";

export const HOSTNAME = "FUA layouts";
export const COLOURS = { backdrop: [0, 200, 200], row: [0, 0, 200], cursor: [255, 110, 0] };

const cursor = framed(20, 19, 0, COLOURS.cursor);
export const PICTURES = { ZXBACK: framed(32, 20, 0, COLOURS.backdrop), ZXROW: framed(10, 10, 0, COLOURS.row), M_SKULL1: cursor, M_SKULL2: cursor };

export const ROW_HEIGHT = 24;
const SHARED = "backdrop ZXBACK\nrow { selected picture ZXROW }\n";
export const STYLES = { stacked: `${SHARED}layout stacked\nrowheight ${ROW_HEIGHT}\n`, classic: `${SHARED}layout classic\n` };

// [Doruk-Aksoy] The menu's units between the details' first two lines, the ruler every other size is judged by.
export const TITLE_STEP = 14;

// [Doruk-Aksoy] With no panels most of the frame is the backdrop; with them it is only the margin around them.
export const BARE_SHARE = 0.55;

// [Doruk-Aksoy] The longest run of matching pixels down one column.
export function tallestRun(img, match, x) {
  let best = 0, run = 0;
  for (let y = 0; y < img.h; y++) best = Math.max(best, (run = match(pixelOf(img, x, y)) ? run + 1 : 0));
  return best;
}

// [Doruk-Aksoy] The row and the details' own lines, told apart by the row coming first down the screen.
export function readLayout(texts, name) {
  const at = (re) => texts.filter((t) => re.test(t.text.trim())).sort((a, b) => a.y - b.y);
  const names = texts.filter((t) => t.text.trim() === name).sort((a, b) => a.y - b.y);
  return { row: names[0], title: names[1], map: at(/^MAP01/)[0], players: at(/^\d+\/\d+$/)[0], files: at(/^freedoom2\.wad$/i)[0], who: at(/^No one playing$/)[0], join: at(/^JOIN$/)[0] };
}

export function judgeLayoutFrom(label, layout, { texts, name = HOSTNAME, width, height, rowRun, backdrop, cursor }) {
  const found = readLayout(texts, name);
  const missing = Object.entries(found).filter(([, t]) => !t).map(([k]) => k);
  if (missing.length) return { line: `FAIL ${label}: nothing on the screen reads as ${missing.join(", ")}`, failed: 1 };

  const { row, title, map, players, files, who, join } = found;
  const faults = [];
  const unit = (map.y - title.y) / TITLE_STEP;
  if (title.y <= row.y + ROW_HEIGHT * unit || join.y <= title.y) faults.push("the details are not under the list");
  if (join.x > width / 2) faults.push(`JOIN is at ${join.x} of ${width}, not under the server's name`);
  if (!(title.x < files.x && files.x < who.x) || files.y !== title.y || who.y !== title.y) faults.push("the name, files and players are not side by side");
  if (players.x < width * 0.7) faults.push(`the player count is at ${players.x} of ${width}, so the list is not as wide as the menu`);

  const share = backdrop / (width * height);
  if (layout === "stacked") {
    if (Math.abs(rowRun - ROW_HEIGHT * unit) > 2) faults.push(`a row is ${rowRun} pixels tall, not ${Math.round(ROW_HEIGHT * unit)}`);
    if (share > BARE_SHARE) faults.push("the panels are missing");
    if (Math.abs(row.w - title.w) > 2) faults.push(`the rows changed font, their name ${row.w} pixels wide beside ${title.w} in the details`);
  } else {
    if (share < BARE_SHARE) faults.push(`the backdrop shows through ${Math.round(share * 100)}% of the frame, so a panel covers it`);
    if (row.w < title.w * 1.3) faults.push(`the row's name is ${row.w} pixels wide beside ${title.w} in the details, not in BigFont`);
    if (cursor < 60) faults.push(`the main menu's cursor drew ${cursor} pixels`);
  }
  return { line: `${faults.length ? "FAIL" : "PASS"} ${label}: ${faults.length ? faults.join("; ") : `details under a full-width list, rows ${rowRun} pixels tall, backdrop ${Math.round(share * 100)}%`}`, failed: faults.length ? 1 : 0 };
}

export async function judgeNetplay(set, label, { config }) {
  const { captureVulkan } = await import("../src/shot.mjs");
  const { decodePNG } = await import("../src/pngcore.mjs");

  const { c, name, texts } = await openLanBrowser(set, HOSTNAME, "PUBLIC");
  const shot = await captureVulkan(c, path.join(tempDir("browserlayouts-"), "menu.png"));
  if (!shot) return { line: `FAIL ${label}: no frame captured`, failed: 1 };

  const img = decodePNG(shot);
  const count = (rgb) => countMatching(img, near(rgb), img.h);
  // [Doruk-Aksoy] Between the name and the player count, where a row has no text of its own.
  return judgeLayoutFrom(label, config.name, { name, texts, width: img.w, height: img.h, rowRun: tallestRun(img, near(COLOURS.row), Math.round(img.w * 0.6)),
    backdrop: count(COLOURS.backdrop), cursor: count(COLOURS.cursor) });
}

export const CONFIGS = Object.keys(STYLES).map((name) => ({ name, players: 0, broadcast: true, wad: buildBrowserPicturesWad(STYLES[name], PICTURES) }));

runScenarioIfMain(import.meta.url, () => ({ name: "browserlayouts", wad: CONFIGS[0].wad, maps: ["MAP01"], configs: CONFIGS, judgeNetplay }), compareNetplay);
