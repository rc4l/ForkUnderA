// [Doruk-Aksoy] GAMEINFO's fua_translationpalette under a PLAYPAL that retints the suit entries 112-127: exit 0 when the stripes' suit greens still take the player's and DECORATE's colours and the off-palette stripes keep their own.
//
// usage:  node scenarios/translationpalette.mjs [port]
import { runScenarioIfMain, compareSequence } from "../src/template.mjs";
import { iwadPalette } from "./acsranges.mjs";
import { buildPartialTranslationPk3, VANTAGES, STEPS, BOXES } from "./partialtranslation.mjs";

export const MAPINFO = "gameinfo\n{\n\tfua_partialtranslations = true\n\tfua_translationpalette = \"ZXREFPAL\"\n}\n";

// [Doruk-Aksoy] Palette bytes; `retint` turns 112-127 to a magenta ramp, as a map pack's own PLAYPAL may retint them, so the suit greens match nothing there.
export function paletteBytes({ retint = false } = {}) {
  const pal = iwadPalette();
  if (retint) for (let i = 112; i < 128; i++) pal[i] = [255 - 12 * (i - 112), 0, 255 - 12 * (i - 112)];
  return Buffer.from(pal.flat());
}

// [Doruk-Aksoy] partialtranslation's maps with the retinted PLAYPAL (14 copies, as Doom's) and the IWAD's own palette as the reference.
export function buildTranslationPalettePk3() {
  return buildPartialTranslationPk3({ mapinfo: MAPINFO, extra: [
    { name: "PLAYPAL.lmp", data: Buffer.concat(Array(14).fill(paletteBytes({ retint: true }))) },
    { name: "ZXREFPAL.lmp", data: paletteBytes() },
  ] });
}

runScenarioIfMain(import.meta.url, () => ({ name: "translationpalette", wad: buildTranslationPalettePk3(), maps: ["MAP01"],
  vantages: VANTAGES, steps: STEPS, boxes: BOXES }), compareSequence);
