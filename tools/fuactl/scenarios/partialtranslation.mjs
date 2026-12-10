// [Doruk-Aksoy] GAMEINFO's fua_partialtranslations on a true-colour sprite under the player's colours and under a DECORATE translation: exit 0 when its off-palette stripes draw as the untranslated sprite's and its suit stripes take the new colour.
//
// usage:  node scenarios/partialtranslation.mjs [port]
import { UdmfMap, wad, mapLumps, pk3 } from "../src/udmf.mjs";
import { runScenarioIfMain, compareSequence } from "../src/template.mjs";
import { acsScripts, callSpecial, PCD, SCRIPT } from "../src/acs.mjs";
import { SPECIAL } from "../src/doomnums.mjs";
import { encodePNG } from "../src/pngcore.mjs";
import { iwadPalette } from "./acsranges.mjs";

const STRIPES_NUM = 30300, STRIPES_RED_NUM = 30301, TID = 7;
const SIZE = 64, STRIPE = SIZE / 4;
// [Doruk-Aksoy] Colours no Doom palette holds, which the old path moved onto its nearest entry.
export const CYAN = [40, 200, 220], PURPLE = [150, 40, 220];

// [Doruk-Aksoy] A 64x64 opaque sprite of four upright stripes: cyan, two of the palette's suit greens, purple.
export function stripesPng(palette = iwadPalette()) {
  const columns = [CYAN, palette[114], palette[122], PURPLE];
  const rgb = Buffer.alloc(SIZE * SIZE * 3);
  for (let y = 0; y < SIZE; y++)
    for (let x = 0; x < SIZE; x++) rgb.set(columns[Math.floor(x / STRIPE)], (y * SIZE + x) * 3);
  return encodePNG(SIZE, SIZE, rgb, { grab: [SIZE / 2, SIZE] });
}

export const DECORATE = ["", " Translation \"112:127=176:191\""].map((t, i) =>
  `actor ZxStripes${i ? "Red" : ""} ${i ? STRIPES_RED_NUM : STRIPES_NUM}\n{\n\tScale 2.0\n\t+NOGRAVITY${t}\n\tStates\n\t{\n\tSpawn:\n\t\tZXPT A -1 Bright\n\t\tStop\n\t}\n}\n`).join("");

export const MAPINFO = "gameinfo\n{\n\tfua_partialtranslations = true\n}\n";

// [Doruk-Aksoy] A lit room with the stripes standing in it; `players` gives them the player's colours from an ENTER script.
function room(type, players) {
  const m = new UdmfMap();
  m.room(0, 0, 1024, 1024, { heightfloor: 0, heightceiling: 256, texturefloor: "FLOOR4_8", textureceiling: "CEIL3_5", lightlevel: 255 },
    () => ({ side: { texturemiddle: "BROWN1" } }));
  m.thing({ x: 512, y: 128, angle: 90, type: 1 });
  m.thing({ x: 512, y: 640, angle: 270, type, id: TID });
  const behavior = players ? acsScripts([{ code: [...callSpecial(SPECIAL.Thing_SetTranslation, [TID, -1]), PCD.TERMINATE], type: SCRIPT.ENTER }]) : undefined;
  return wad(mapLumps(players ? "MAP01" : type === STRIPES_NUM ? "MAP02" : "MAP03", m, behavior ? { behavior } : {}));
}

// [Doruk-Aksoy] MAP01 the player's colours, MAP02 none, MAP03 a DECORATE translation; `mapinfo` the MAPINFO text (false for none) and `extra` more files.
export function buildPartialTranslationPk3({ mapinfo = MAPINFO, extra = [] } = {}) {
  return pk3([
    { name: "maps/MAP01.wad", data: room(STRIPES_NUM, true) },
    { name: "maps/MAP02.wad", data: room(STRIPES_NUM, false) },
    { name: "maps/MAP03.wad", data: room(STRIPES_RED_NUM, false) },
    { name: "decorate.txt", data: Buffer.from(DECORATE, "latin1") },
    ...(mapinfo ? [{ name: "mapinfo.txt", data: Buffer.from(mapinfo, "latin1") }] : []),
    { name: "sprites/ZXPTA0.png", data: stripesPng() },
    ...extra,
  ]);
}

// [Doruk-Aksoy] 256 units in front of the stripes, which then span the frame's middle fifth.
const AT = { x: 512, y: 384, z: 0, angle: 90, pitch: 0 };
export const VANTAGES = [{ name: "stripes", at: AT }];

export const STEPS = [
  { name: "player", commands: ['color "ff 00 00"', "map MAP01", 3000, AT, 1500] },
  { name: "own", commands: ["map MAP02", 3000, AT, 1500] },
  { name: "decorate", commands: ["map MAP03", 3000, AT, 1500] },
];

// [Doruk-Aksoy] Each stripe's box inside its edges, the sprite spanning x 0.406 to 0.594 at this distance.
const ROWS = [0.3, 0.5];
const CYAN_BOX = [0.415, ROWS[0], 0.445, ROWS[1]], SUIT_BOX = [0.462, ROWS[0], 0.538, ROWS[1]], PURPLE_BOX = [0.555, ROWS[0], 0.585, ROWS[1]];
const judged = (step) => ({
  [`${step}_cyan`]: { box: CYAN_BOX, pair: [step, "own"], ceiling: 0.5 },
  [`${step}_purple`]: { box: PURPLE_BOX, pair: [step, "own"], ceiling: 0.5 },
  [`${step}_suit`]: { box: SUIT_BOX, pair: [step, "own"], floor: 10 },
});
export const BOXES = { MAP01: { ...judged("player"), ...judged("decorate") } };

runScenarioIfMain(import.meta.url, () => ({ name: "partialtranslation", wad: buildPartialTranslationPk3(), maps: ["MAP01"],
  vantages: VANTAGES, steps: STEPS, boxes: BOXES }), compareSequence);
