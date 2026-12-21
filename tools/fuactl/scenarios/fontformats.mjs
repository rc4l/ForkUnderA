// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy
//
// [Doruk-Aksoy] Folder, sheet and hex fonts judged against UZDoom: MAP01's OPEN script leaves one HudMessage up in each, and each must draw as UZDoom draws it.
//
// usage:  node scenarios/fontformats.mjs [port]
import { Buffer } from "node:buffer";
import { UdmfMap, wad, mapLumps, pk3 } from "../src/udmf.mjs";
import { encodePNG } from "../src/pngcore.mjs";
import { runScenarioIfMain, uzdoomVsOurs } from "../src/template.mjs";
import { acs0, hudMessage, setHudSize, PCD } from "../src/acs.mjs";

// [Doruk-Aksoy] A glyph of stripes in two colours, so a glyph out of place, cut wrong or reduced to the palette reads as different pixels.
export function stripes(w, h, a, b, step = 2) {
  const px = Buffer.alloc(w * h * 3);
  for (let y = 0; y < h; y++) for (let x = 0; x < w; x++) px.set(((x + y) / step | 0) % 2 ? b : a, (y * w + x) * 3);
  return px;
}

// [Doruk-Aksoy] Cells side by side in one picture, as a sheet font's picture holds them.
export function sheet(cells, w, h) {
  const px = Buffer.alloc(cells.length * w * h * 3);
  for (let y = 0; y < h; y++) cells.forEach((c, k) => c.copy(px, (y * cells.length * w + k * w) * 3, y * w * 3, (y + 1) * w * 3));
  return px;
}

export const SHEET_CELL = { w: 8, h: 10 };
const png = (name, w, h, px) => ({ name, data: encodePNG(w, h, px) });

// [Doruk-Aksoy] A folder font with kerning and a space width from font.inf, a sheet font cut into three cells, and BigFont replaced by a folder.
export function fontFiles() {
  const { w, h } = SHEET_CELL;
  const cells = [[255, 60, 60], [60, 220, 60], [80, 120, 255]].map((c) => stripes(w, h, c, [250, 250, 120], 3));
  return [
    { name: "fonts/zxfold/font.inf", data: "// [Doruk-Aksoy] two units between glyphs\nKerning 2\nSpaceWidth 6\n" },
    png("fonts/zxfold/0041.png", 10, 12, stripes(10, 12, [255, 80, 0], [40, 40, 200])),
    png("fonts/zxfold/0042.png", 10, 12, stripes(10, 12, [0, 200, 200], [200, 0, 120], 3)),
    { name: "fonts/zxsheet/font.inf", data: "CellSize 8, 10\n" },
    png("fonts/zxsheet/0041.png", w * cells.length, h, sheet(cells, w, h)),
    png("fonts/bigfont/0041.png", 14, 16, stripes(14, 16, [255, 255, 255], [120, 60, 0])),
    png("fonts/bigfont/0042.png", 14, 16, stripes(14, 16, [255, 0, 255], [0, 80, 0], 4)),
  ];
}

const CR = { GOLD: 5, RED: 6, UNTRANSLATED: 11 };

// [Doruk-Aksoy] Each line: its font, its text, its colour, and its top in the 320x200 HUD.
export const LINES = [
  { name: "folder", font: "ZXFOLD", text: "AB A", color: CR.UNTRANSLATED, y: 20 },
  { name: "sheet", font: "ZXSHEET", text: "ABC", color: CR.UNTRANSLATED, y: 45 },
  { name: "bigfont", font: "BIGFONT", text: "BA", color: CR.UNTRANSLATED, y: 70 },
  { name: "hexsmall", font: "NEWSMALLFONT", text: "Hex", color: CR.RED, y: 100 },
  { name: "hexconsole", font: "NEWCONSOLEFONT", text: "Con", color: CR.GOLD, y: 130 },
];
export const HUD_X = 40;

function script() {
  const strings = LINES.flatMap((l) => [l.font, l.text]);
  return acs0([...setHudSize(320, 200),
    ...LINES.flatMap((l, i) => [PCD.PUSHNUMBER, 2 * i, PCD.SETFONT,
      ...hudMessage(2 * i + 1, { id: 20 + i, color: l.color, hold: 0, x: HUD_X + 0.1, y: l.y + 0.1 })]),
    PCD.TERMINATE], strings);
}

// [Doruk-Aksoy] One dim room, the player facing its north wall, so text reads against a flat backdrop.
export function buildFontFormatsPk3() {
  const m = new UdmfMap();
  m.room(0, 0, 512, 512, { heightfloor: 0, heightceiling: 160, texturefloor: "FLOOR4_8", textureceiling: "CEIL3_5", lightlevel: 96 },
    () => ({ side: { texturemiddle: "STARTAN2" } }));
  m.thing({ x: 256, y: 128, angle: 90, type: 1 });
  return pk3([{ name: "maps/MAP01.wad", data: wad(mapLumps("MAP01", m, { behavior: script() })) }, ...fontFiles()]);
}

export const VANTAGES = [{ name: "north", at: { x: 256, y: 128, z: 0, angle: 90, pitch: 0 } }];

// [Doruk-Aksoy] A 320x200 HUD on 1280x720 is 3.6 pixels a unit from x 64; each box holds its line's text and the space to its right.
const toX = (u) => (64 + u * 3.6) / 1280;
const toY = (u) => (u * 3.6) / 720;
export const BOXES = { MAP01: Object.fromEntries(LINES.map((l) =>
  [l.name, { box: [toX(HUD_X - 2), toY(l.y - 2), toX(HUD_X + 60), toY(l.y + 22)], ceiling: 1.5 }])) };

// [Doruk-Aksoy] No status bar on either side, so nothing but the text differs from the room.
export const SIDES = uzdoomVsOurs({ cvars: { screenblocks: 12 } });

runScenarioIfMain(import.meta.url, () => ({ name: "fontformats", wad: buildFontFormatsPk3(), maps: ["MAP01"],
  vantages: VANTAGES, boxes: BOXES, sides: SIDES }));
