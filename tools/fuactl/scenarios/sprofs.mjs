// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy
//
// [Doruk-Aksoy] SPROFS judged against UZDoom: each room holds one sprite whose SPROFS entry moves it or, by its rules, leaves it.

import { UdmfMap, wad, mapLumps } from "../src/udmf.mjs";
import { runScenarioIfMain } from "../src/template.mjs";
import { encodePNG, solidRGB } from "../src/pngcore.mjs";

// [Doruk-Aksoy] Name, thing type, and whether its SPROFS entry should move it.
export const ROOMS = [
  ["OWNFILE", 2028, true],    // [Doruk-Aksoy] COLUA0 replaced whole by this wad, moved with no scope
  ["IWAD", 47, true],         // [Doruk-Aksoy] SMITA0 from the IWAD, moved by "iwad"
  ["NOSCOPE", 48, false],     // [Doruk-Aksoy] ELECA0 from the IWAD, left by an entry with no scope
  ["PARTLY", 15, false],      // [Doruk-Aksoy] PLAYN0 left by "iwad" because this wad replaces PLAYA1
  ["FORCED", 21, true],       // [Doruk-Aksoy] SARGN0 moved by "iwadforced" though this wad replaces SARGA1
];
const ROOM_STEP = 640;

export const SPROFS = [
  "// [Doruk-Aksoy] Each entry's offsets are far from the sprite's own, so a move shows.",
  "COLUA0, 40, 90",
  "SMITA0, -10, 70, iwad",
  "ELECA0, 60, 30",
  "PLAYN0, 70, 50, iwad",
  "SARGN0, -40, 100, iwadforced",
  "// [Doruk-Aksoy] The pistol moves too, for a look with r_drawplayersprites on, which the template turns off.",
  "PISGA0, -40, -60, iwad",
].join("\n");

export function buildSprofsWad() {
  const m = new UdmfMap();
  const props = { heightfloor: 0, heightceiling: 128, texturefloor: "FLOOR4_8", textureceiling: "CEIL3_5", lightlevel: 255 };
  ROOMS.forEach(([, type], i) => {
    const x0 = i * ROOM_STEP;
    m.room(x0, 0, x0 + 512, 512, props, () => ({ side: { texturemiddle: "BROWN1" } }));
    if (type) m.thing({ x: x0 + 256, y: 256, angle: 270, type });
  });
  m.thing({ x: 256, y: 40, angle: 90, type: 1 });
  const lamp = encodePNG(24, 48, solidRGB(24, 48, [230, 40, 200]));
  const unseen = encodePNG(8, 8, solidRGB(8, 8, [0, 255, 0]));
  return wad([
    { name: "SPROFS", data: SPROFS },
    { name: "S_START", data: "" },
    { name: "COLUA0", data: lamp },
    { name: "PLAYA1", data: unseen },
    { name: "SARGA1", data: unseen },
    { name: "S_END", data: "" },
    ...mapLumps("MAP01", m),
  ]);
}

export const VANTAGES = ROOMS.map(([name], i) => ({ name, at: { x: i * ROOM_STEP + 256, y: 40, z: 0, angle: 90, pitch: 0 } }));

// [Doruk-Aksoy] A room's box takes its sprite in both places, the raised demon's a wider one.
const SPRITE = [0.4, 0.25, 0.6, 0.7];
const WIDE = [0.38, 0.2, 0.72, 0.7];
export const BOXES = { MAP01: Object.fromEntries(ROOMS.map(([name]) =>
  [name, { vantage: name, box: name === "FORCED" ? WIDE : SPRITE, ceiling: 1.5 }])) };

runScenarioIfMain(import.meta.url, () => ({ name: "sprofs", wad: buildSprofsWad(), maps: ["MAP01"],
  vantages: VANTAGES, boxes: BOXES }));
