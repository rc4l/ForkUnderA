// [Doruk-Aksoy] Sprites drawn from cropped textures against their whole framed canvases in one paused frame: exit 0 when sprites really took cropped textures and no pixel differs, with and without the sprite atlas.
// [Doruk-Aksoy] The room holds a TEXTURES sprite whose picture is a small part of a large canvas, the same canvas translated and scaled, an imp seen from a mirrored rotation, and the player's weapon.
//
// usage:  node scenarios/spritecrop.mjs [port]
import os from "node:os";
import path from "node:path";
import { UdmfMap, wad, mapLumps } from "../src/udmf.mjs";
import { runScenarioIfMain, compareEachLaunch } from "../src/template.mjs";
import { decodePNG, boxDiffMax } from "../src/pngcore.mjs";
import { frozenAB } from "../src/shot.mjs";
import { THING } from "../src/doomnums.mjs";
import * as cap from "../src/capture.mjs";

// [Doruk-Aksoy] A 256-square canvas holding one lamp off its centre, as a mod's TEXTURES sprites leave most of theirs empty.
const TEXTURES = `Sprite "ZXCRA0", 256, 256
{
  Offset 128, 236
  Patch "COLUA0", 150, 188
}
`;
export const CROP_THINGS = { canvas: 15030, translated: 15031, small: 15032, large: 15033, imp: 15034 };
const DECORATE = `actor ZXCanvasLamp ${CROP_THINGS.canvas}\n{\n  +SOLID\n  Radius 16\n  Height 48\n  States\n  {\n  Spawn:\n    ZXCR A -1\n    Stop\n  }\n}\n`
  + `actor ZXCanvasRed : ZXCanvasLamp ${CROP_THINGS.translated}\n{\n  Translation "0:255=176:191"\n}\n`
  + `actor ZXCanvasSmall : ZXCanvasLamp ${CROP_THINGS.small}\n{\n  Scale 0.37\n}\n`
  + `actor ZXCanvasLarge : ZXCanvasLamp ${CROP_THINGS.large}\n{\n  Scale 1.7\n}\n`
  + `actor ZXStillImp ${CROP_THINGS.imp}\n{\n  +SOLID\n  Radius 20\n  Height 56\n  States\n  {\n  Spawn:\n    TROO A -1\n    Stop\n  }\n}\n`;

// [Doruk-Aksoy] A lit room with the sprites spread before the player at several depths, the imps turned so one shows a mirrored rotation.
export function buildSpriteCropWad() {
  const m = new UdmfMap();
  m.room(0, 0, 512, 512, { heightfloor: 0, heightceiling: 192, texturefloor: "FLOOR4_8", textureceiling: "CEIL3_5", lightlevel: 192 },
    () => ({ side: { texturemiddle: "STARTAN2" } }));
  m.thing({ x: 256, y: 48, angle: 90, type: 1 });
  m.thing({ x: 200, y: 170, angle: 270, type: CROP_THINGS.canvas });
  m.thing({ x: 300, y: 200, angle: 270, type: CROP_THINGS.translated });
  m.thing({ x: 240, y: 130, angle: 270, type: CROP_THINGS.small });
  m.thing({ x: 330, y: 330, angle: 270, type: CROP_THINGS.large });
  m.thing({ x: 160, y: 260, angle: 315, type: CROP_THINGS.imp });
  m.thing({ x: 380, y: 240, angle: 225, type: CROP_THINGS.imp });
  m.thing({ x: 260, y: 300, angle: 270, type: THING.Column });
  return wad([{ name: "TEXTURES", data: TEXTURES }, { name: "DECORATE", data: DECORATE }, ...mapLumps("MAP01", m)]);
}

const AT = { x: 256, y: 48, z: 0, angle: 90, pitch: 0 };
export const SIDES = [{ name: "per-material", launchCvars: { fua_dg_bindless: "0" } }];
const CROPS = /sprite crops: (\d+) materials/;
// [Doruk-Aksoy] The frame below the console's notify lines, which the cvar changes print, the weapon and status bar included.
const JUDGED = [0, 0.07, 1, 1];

// [Doruk-Aksoy] The count of cropped sprite materials fua_dg_sprite_crops reports, NaN when it printed none.
export function parseSpriteCrops(text) {
  const m = CROPS.exec(text || "");
  return m ? Number(m[1]) : NaN;
}

// [Doruk-Aksoy] The pair's verdict: some sprites must have taken cropped textures, and no pixel may differ by more than repeating the frame does.
export function judgeSpriteCrop(label, { crops, changed, noise }) {
  if (!(crops > 0)) return { line: `FAIL ${label}: no sprite took a cropped texture`, failed: 1 };
  if (!(changed <= noise)) return { line: `FAIL ${label}: cropping changed a pixel by ${changed} against ${noise} between repeated frames`, failed: 1 };
  return { line: `PASS ${label}: ${crops} cropped sprites, the largest pixel difference ${changed} against ${noise} between repeated frames`, failed: 0 };
}

// [Doruk-Aksoy] One pair: the frame with whole canvases, cropped, then whole again, judged per pixel.
async function pairOn(c, label) {
  await c.rpc("player.setpos", { ...AT });
  await cap.waitTics(c, 35);
  const files = await frozenAB(c, { cvar: "fua_dg_sprite_crop", values: ["0", "1"], at: AT, outDir: path.join(os.tmpdir(), "fuactl-spritecrop"), tag: `spritecrop_${label.replace(/\W+/g, "_")}` });
  if (files.some((f) => !f)) return { line: `FAIL ${label}: a capture came back empty`, failed: 1 };
  const [A, B, A2] = files.map((f) => decodePNG(f));
  const crops = parseSpriteCrops(await cap.exec(c, "fua_dg_sprite_crops", { quietMs: 400 }));
  return judgeSpriteCrop(label, { crops, changed: boxDiffMax(A, B, JUDGED, 1), noise: boxDiffMax(A, A2, JUDGED, 1) });
}

export async function judgeLaunch(c, inst, label) {
  await cap.exec(c, "fua_dg_spriteatlas 1");
  const atlas = await pairOn(c, `${label} from the atlas`);
  await cap.exec(c, "fua_dg_spriteatlas 0");
  const own = await pairOn(c, `${label} on their own bindings`);
  const all = [atlas, own];
  return { line: all.map((r) => r.line).join("\n"), failed: all.reduce((n, r) => n + r.failed, 0) };
}

runScenarioIfMain(import.meta.url, () => ({ name: "spritecrop", wad: buildSpriteCropWad(), maps: ["MAP01"], sides: SIDES, judgeLaunch }),
  compareEachLaunch);
