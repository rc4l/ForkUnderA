// [Doruk-Aksoy] HudMessage text scaled by the screen as UZDoom scales it (features/textscale), at 1280x800: exit 0 when the default draws it as a 640x400 virtual screen does, twice the size scaling off draws.
//
// usage:  node scenarios/textscale.mjs [port]
import { UdmfMap, wad, mapLumps } from "../src/udmf.mjs";
import { runScenarioIfMain, MUTE } from "../src/template.mjs";
import { acs0, hudMessage, PCD } from "../src/acs.mjs";

export const SIZE = [1280, 800];
// [Doruk-Aksoy] Where the message is centred, in frame fractions.
export const AT = { x: 0.5, y: 0.3 };

// [Doruk-Aksoy] One dim room whose OPEN script holds a plain HudMessage, which SetHudSize leaves to the text scale.
export function buildTextScaleWad() {
  const m = new UdmfMap();
  m.room(0, 0, 512, 512, { heightfloor: 0, heightceiling: 160, texturefloor: "FLOOR4_8", textureceiling: "CEIL3_5", lightlevel: 96 },
    () => ({ side: { texturemiddle: "STARTAN2" } }));
  m.thing({ x: 256, y: 128, angle: 90, type: 1 });
  const behavior = acs0([...hudMessage(0, { id: 1, color: 9, hold: 0, ...AT }), PCD.TERMINATE], ["TEXT SCALED BY THE SCREEN"]);
  return wad(mapLumps("MAP01", m, { behavior }));
}

export const VANTAGES = [{ name: "north", at: { x: 256, y: 128, z: 0, angle: 90, pitch: 0 } }];

const PLAIN = { ...MUTE, screenblocks: 12, crosshair: 0 };
// [Doruk-Aksoy] The defaults; a 640x400 virtual screen, which is the automatic size at 1280x800 by construction; and scaling off, which the old default was.
export const SIDES = [
  { name: "auto", launchCvars: PLAIN },
  { name: "oracle", launchCvars: { ...PLAIN, con_scaletext: 1, con_virtualwidth: 640, con_virtualheight: 400 } },
  { name: "off", launchCvars: { ...PLAIN, con_scaletext: 0 } },
];

const TEXT = [AT.x - 0.12, AT.y - 0.03, AT.x + 0.12, AT.y + 0.03];
export const BOXES = { MAP01: {
  scaled: { box: TEXT, pair: ["auto", "oracle"], ceiling: 1, block: 4 },
  bigger: { box: TEXT, pair: ["auto", "off"], ceiling: 255, floor: 5, block: 4 },
} };

runScenarioIfMain(import.meta.url, () => ({ name: "textscale", wad: buildTextScaleWad(), maps: ["MAP01"],
  vantages: VANTAGES, boxes: BOXES, sides: SIDES, size: SIZE }));
