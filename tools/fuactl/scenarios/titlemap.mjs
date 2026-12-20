// [Doruk-Aksoy] A TITLEMAP drawn as the title screen, as a mod's title sequence plays behind the menu: exit 0 when the title shows the same room the map shows when it is played.
//
// usage:  node scenarios/titlemap.mjs [port]
import { UdmfMap, wad, mapLumps } from "../src/udmf.mjs";
import { runScenarioIfMain, compareSequence, writeTemplateFile, FREEDOOM1, FREEDOOM2 } from "../src/template.mjs";
import { slashed } from "../src/launch.mjs";

export const NAME = "titlemap";

// [Doruk-Aksoy] One bright room named TITLEMAP, which the engine runs as the title whenever a wad has a map of that name.
export function buildTitleMapWad() {
  const m = new UdmfMap();
  m.room(0, 0, 1024, 1024, { heightfloor: 0, heightceiling: 256, texturefloor: "FLOOR4_8",
    textureceiling: "CEIL3_5", lightlevel: 224 }, () => ({ side: { texturemiddle: "STARTAN2" } }));
  m.thing({ x: 512, y: 200, angle: 90, type: 1 });
  return wad(mapLumps("TITLEMAP", m));
}

// [Doruk-Aksoy] Only the room on screen, in the level and at the title alike.
const PLAIN = ["screenblocks 12", "r_drawplayersprites 0", "crosshair 0", "show_messages 0"];

// [Doruk-Aksoy] The map played, then the title: over to another IWAD and back to the launch's set with no map, which goes to the title, and the title runs TITLEMAP.
export function titleSteps(wadPath, iwad = FREEDOOM2) {
  return [
    { name: "level", commands: [...PLAIN, 500] },
    { name: "title", commands: [`wad_reload ${slashed(FREEDOOM1)}`, 3000, `wad_reload ${slashed(iwad)} ${slashed(wadPath)}`, 4000, ...PLAIN, 500] },
  ];
}

// [Doruk-Aksoy] The title stands where the level starts, so the two pictures are of one view; the backend drew the title black because it set up only levels being played.
export const BOXES = { TITLEMAP: { room: { box: [0.05, 0.05, 0.95, 0.95], pair: ["level", "title"], ceiling: 2 } } };

runScenarioIfMain(import.meta.url, () => {
  const data = buildTitleMapWad();
  return { name: NAME, wad: data, maps: ["TITLEMAP"], vantages: [{ name: "start", at: null }],
    steps: titleSteps(writeTemplateFile(NAME, data)), boxes: BOXES };
}, compareSequence);
