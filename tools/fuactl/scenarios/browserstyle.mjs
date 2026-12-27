// [Doruk-Aksoy] The online menu restyled by FUABROWS lumps (features/menu-style): exit 0 when its panels and lit tab are drawn in the lump's colours, a font too tall for
// its rows and a malformed later lump are reported, and the link prompt and a FUAPanelListMenu take the tab bar's FUAHEADR colours.
//
// usage:  node scenarios/browserstyle.mjs [port]
import path from "node:path";
import { UdmfMap, wad, mapLumps } from "../src/udmf.mjs";
import { runScenarioIfMain, compareEachLaunch } from "../src/template.mjs";
import { readMenu } from "../src/ui.mjs";
import { readEngineLog } from "../src/netplay.mjs";
import { countMatching } from "./headerpictures.mjs";
import { tempDir } from "../src/tempdir.mjs";
import * as cap from "../src/capture.mjs";

// [Doruk-Aksoy] The host and detail panels take the main panel's red too, so either opening tab shows it.
export const STYLE = [
  "font BigFont",
  "corners 0",
  "panel main { top FF0000 1 bottom FF0000 1 }",
  "panel host { top FF0000 1 bottom FF0000 1 }",
  "panel detail { top FF0000 1 bottom FF0000 1 }",
  "tab lit { top 00FF00 1 bottom 00FF00 1 text Black }",
].join("\n");

// [Doruk-Aksoy] A second lump that fails on its last line, so its blue panel may not land.
export const BROKEN = "panel main { top 0000FF 1 bottom 0000FF 1 }\ntab bogus { }\n";

export const HEADER = "bar { top 800080 1 bottom 800080 1 }";
export const MENUDEF = "ListMenu \"SampleCard\"\n{\n  Class \"FUAPanelListMenu\"\n  Font \"SmallFont\"\n  Position 100, 60\n  LineSpacing 16\n"
  + "  TextItem \"Sample One\", \"o\", \"OptionsMenu\"\n  TextItem \"Sample Two\", \"t\", \"OptionsMenu\"\n}\n";

const near = (want, by) => (px) => px.every((v, i) => Math.abs(v - want[i]) < by);
export const isRed = near([255, 0, 0], 30);
export const isGreen = near([0, 255, 0], 30);
export const isBlue = near([0, 0, 255], 30);
// [Doruk-Aksoy] The cards keep their own 0.93 opacity, so what is behind them shows a little.
export const isPurple = near([128, 0, 128], 30);

// [Doruk-Aksoy] The menu's panel is most of the frame, a lit tab a few hundred pixels, and a card over a twentieth of it with the bar's own rows left out.
export const MIN_PANEL = 0.3;
export const MIN_TAB_PIXELS = 200;
export const MIN_CARD = 0.02;
export const BAR_ROWS = 0.12;

export function buildBrowserStyleWad() {
  const m = new UdmfMap();
  m.room(0, 0, 512, 256, { heightfloor: 0, heightceiling: 128, texturefloor: "FLOOR4_8", textureceiling: "CEIL3_5",
    lightlevel: 192 }, () => ({ side: { texturemiddle: "STARTAN2" } }));
  m.thing({ x: 64, y: 128, angle: 0, type: 1 });
  return wad([...mapLumps("MAP01", m), { name: "FUABROWS", data: STYLE }, { name: "FUABROWS", data: BROKEN },
    { name: "FUAHEADR", data: HEADER }, { name: "MENUDEF", data: MENUDEF }]);
}

// [Doruk-Aksoy] The share of a decoded frame's pixels that match, below its top `skip` share of rows.
export function shareMatching(img, match, skip = 0) {
  return (countMatching(img, match, img.h) - (skip ? countMatching(img, match, Math.round(skip * img.h)) : 0)) / (img.w * img.h);
}

// [Doruk-Aksoy] The verdict from the browser's colours and texts, the two cards' purple shares and the engine's log.
export function judgeBrowserStyleFrom(label, { panel, tabPixels, blue, texts, prompt, card, log }) {
  const faults = [];
  const pct = (v) => `${(100 * v).toFixed(1)}%`;

  if (panel < MIN_PANEL) faults.push(`the lump's red covers ${pct(panel)} of the online menu's frame, not ${pct(MIN_PANEL)}`);
  if (tabPixels < MIN_TAB_PIXELS) faults.push(`the lit tab drew ${tabPixels} green pixels`);
  if (blue > 0.01) faults.push("the malformed lump's blue panel was drawn");
  if (!texts.some((t) => t.text.trim() === "MULTIPLAYER")) faults.push('no "MULTIPLAYER" tab');
  if (prompt < MIN_CARD) faults.push(`the link prompt drew ${pct(prompt)} of the frame in the tab bar's colour`);
  if (card < MIN_CARD) faults.push(`the panel menu drew ${pct(card)} of the frame in the tab bar's colour`);
  if (!/unknown tab 'bogus', expected one of normal, hot, lit; this FUABROWS is ignored/.test(log)) faults.push("the malformed FUABROWS was not reported");
  if (!/FUABROWS: font 'BigFont' is \d+ tall and the menu holds \d+; using SmallFont/.test(log)) faults.push("the font too tall for the rows was not reported");

  return { line: `${faults.length ? "FAIL" : "PASS"} ${label}: ${faults.length ? faults.join("; ") : `panel ${pct(panel)}, lit tab ${tabPixels} pixels, prompt ${pct(prompt)} and panel menu ${pct(card)} in the lumps' colours, both faults reported`}`, failed: faults.length ? 1 : 0 };
}

export async function judgeBrowserStyle(c, inst, label) {
  const { captureVulkan } = await import("../src/shot.mjs");
  const { decodePNG } = await import("../src/pngcore.mjs");
  const outDir = tempDir("browserstyle-");

  const look = async (name, command) => {
    await cap.exec(c, command, { quietMs: 600 });
    const { texts } = await readMenu(c);
    const shot = await captureVulkan(c, path.join(outDir, `${name}.png`));
    await cap.exec(c, "closemenu");
    if (!shot) throw new Error(`no frame captured of the ${name}`);
    return { texts, img: decodePNG(shot) };
  };

  const browser = await look("browser", "openmenu fua_PlayOnline");
  const prompt = await look("prompt", "fua_openurl https://example.com/");
  const card = await look("card", "openmenu SampleCard");

  return judgeBrowserStyleFrom(label, {
    panel: shareMatching(browser.img, isRed), tabPixels: countMatching(browser.img, isGreen, browser.img.h),
    blue: shareMatching(browser.img, isBlue), texts: browser.texts,
    prompt: shareMatching(prompt.img, isPurple, BAR_ROWS), card: shareMatching(card.img, isPurple, BAR_ROWS), log: readEngineLog(inst) });
}

runScenarioIfMain(import.meta.url, () => ({ name: "browserstyle", wad: buildBrowserStyleWad(), maps: ["MAP01"],
  sides: [{ name: "vk" }], judgeLaunch: judgeBrowserStyle }), compareEachLaunch);
