// [Doruk-Aksoy] The menu tab bar restyled by FUAHEADR lumps (features/global-header): exit 0 when the bar is drawn in the lump's colour, its tabs carry the lump's labels,
// a zoomed bar in BigFont is taller than the shipped one and the menu below clears it, and a later malformed lump is reported and changes nothing.
//
// usage:  node scenarios/headerstyle.mjs [port]
import fs from "node:fs";
import os from "node:os";
import path from "node:path";
import { UdmfMap, wad, mapLumps } from "../src/udmf.mjs";
import { runScenarioIfMain, compareEachLaunch } from "../src/template.mjs";
import { readMenu } from "../src/ui.mjs";
import { readEngineLog } from "../src/netplay.mjs";
import * as cap from "../src/capture.mjs";

export const STYLE = [
  "zoom 200",
  "font \"BigFont\"",
  "bar { top FF0000 1 bottom FF0000 1 edge FF0000 1 }",
  "tab mainmenu { label \"Home Base\" }",
  "tab online { label \"Net Play\" }",
].join("\n");

// [Doruk-Aksoy] A second lump that fails on its last line, so neither its label nor its zoom may land.
export const BROKEN = "zoom 50\ntab online { label \"Broken\" }\nbogus\n";

export const LABELS = ["Home Base", "Net Play"];
export const SHIPPED = ["Main Menu", "Play Online!", "Broken"];
// [Doruk-Aksoy] The Options menu's top row and one below it, named since the console's notify lines also draw at the top of the frame.
export const MENU_ROWS = ["Search", "Customize Controls"];

// [Doruk-Aksoy] The shipped bar is 0.068 of the frame's height at zoom 125 in SmallFont; at zoom 200 in BigFont it must pass a tenth.
export const MIN_BAR_FRACTION = 0.1;

export function buildHeaderStyleWad() {
  const m = new UdmfMap();
  m.room(0, 0, 512, 256, { heightfloor: 0, heightceiling: 128, texturefloor: "FLOOR4_8", textureceiling: "CEIL3_5",
    lightlevel: 192 }, () => ({ side: { texturemiddle: "STARTAN2" } }));
  m.thing({ x: 64, y: 128, angle: 0, type: 1 });
  return wad([...mapLumps("MAP01", m), { name: "FUAHEADR", data: STYLE }, { name: "FUAHEADR", data: BROKEN }]);
}

export const isRed = ([r, g, b]) => r > 220 && g < 40 && b < 40;

// [Doruk-Aksoy] The pixel at x, y of a decoded frame as [r, g, b].
export const pixelOf = (img, x, y) => { const i = (y * img.w + x) * img.channels; return [img.data[i], img.data[i + 1], img.data[i + 2]]; };

// [Doruk-Aksoy] How many rows from the top of column x match, from a decoded frame.
export function rowsMatching(img, match, x = 2) {
  let rows = 0;
  while (rows < img.h && match(pixelOf(img, x, rows))) rows++;
  return rows;
}

// [Doruk-Aksoy] The verdict from the texts drawn over the Options menu, the red rows at the frame's left edge, the frame's height and the engine's log.
export function judgeHeaderStyleFrom(label, { texts, barRows, height, log }) {
  const faults = [];
  const shown = (t) => texts.some((x) => x.text.trim() === t);

  for (const l of LABELS) if (!shown(l)) faults.push(`no "${l}" tab`);
  for (const l of SHIPPED) if (shown(l)) faults.push(`"${l}" was drawn`);

  if (barRows < MIN_BAR_FRACTION * height) faults.push(`the bar is ${barRows} red rows of ${height}, not the lump's colour at zoom 200 in BigFont`);

  const tabs = texts.filter((t) => LABELS.includes(t.text.trim()));
  if (tabs.some((t) => t.y >= barRows)) faults.push("a tab label is drawn below the bar");

  for (const row of MENU_ROWS) {
    const at = texts.find((t) => t.text.trim() === row);
    if (!at) faults.push(`no "${row}" row`);
    else if (at.y < barRows) faults.push(`the menu draws under the bar ("${row}" at ${at.y})`);
  }

  if (!/line 3: unknown keyword 'bogus'; this FUAHEADR is ignored/.test(log)) faults.push("the malformed FUAHEADR was not reported");

  return { line: `${faults.length ? "FAIL" : "PASS"} ${label}: ${faults.length ? faults.join("; ") : `red bar ${barRows} rows of ${height}, lump labels on it, menu below it, malformed lump reported and ignored`}`, failed: faults.length ? 1 : 0 };
}

export async function judgeHeaderStyle(c, inst, label) {
  const { captureVulkan } = await import("../src/shot.mjs");
  const { decodePNG } = await import("../src/pngcore.mjs");

  await cap.exec(c, "openmenu OptionsMenu", { quietMs: 400 });
  const { texts } = await readMenu(c);

  const outDir = fs.mkdtempSync(path.join(os.tmpdir(), "headerstyle-"));
  const shot = await captureVulkan(c, path.join(outDir, "menu.png"));
  if (!shot) return { line: `FAIL ${label}: no frame captured`, failed: 1 };
  const img = decodePNG(shot);
  fs.rmSync(outDir, { recursive: true, force: true });

  await cap.exec(c, "closemenu");
  return judgeHeaderStyleFrom(label, { texts, barRows: rowsMatching(img, isRed), height: img.h, log: readEngineLog(inst) });
}

runScenarioIfMain(import.meta.url, () => ({ name: "headerstyle", wad: buildHeaderStyleWad(), maps: ["MAP01"],
  sides: [{ name: "vk" }], judgeLaunch: judgeHeaderStyle }), compareEachLaunch);
