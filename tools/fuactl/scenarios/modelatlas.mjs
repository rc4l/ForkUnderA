// [Doruk-Aksoy] Translucent and opaque OBJ prisms standing among sprites, on the path with a binding per material: exit 0 when every model surface drew from the sprite atlas
// (its UVs moved onto the page by the vertex shader) and the atlas changed the frame no more than repeating it does, as Complex Doom's tracer models among its sprites need.
//
// usage:  node scenarios/modelatlas.mjs [port], or fuactl scenarios modelatlas [--opengl]
import { UdmfMap, wad, mapLumps, pk3 } from "../src/udmf.mjs";
import { runScenarioIfMain, compareEachLaunch } from "../src/template.mjs";
import { THING } from "../src/doomnums.mjs";
import * as cap from "../src/capture.mjs";
import { parseConsoleJson } from "../src/telemetry.mjs";
import { statOf } from "./ticoverload.mjs";
import { prismObj } from "./objmodel.mjs";
import { SIDES } from "./spriteatlas.mjs";
import { judgeAtlasLaunch } from "./atlastaken.mjs";

// [Doruk-Aksoy] A see-through prism as a tracer is drawn, and a plain one, each an actor of its own.
export const PRISMS = { translucent: 15020, opaque: 15021 };
const DECORATE = `actor ZXPrismTranslucent ${PRISMS.translucent}\n{\n  Radius 8\n  Height 24\n  RenderStyle Translucent\n  Alpha 0.6\n  +NOGRAVITY\n  +NOINTERACTION\n  States\n  {\n  Spawn:\n    ELEC A -1\n    Stop\n  }\n}\n`
  + `actor ZXPrismOpaque ${PRISMS.opaque}\n{\n  Radius 8\n  Height 24\n  +NOGRAVITY\n  +NOINTERACTION\n  States\n  {\n  Spawn:\n    ELEC A -1\n    Stop\n  }\n}\n`;
const MODELDEF = ["ZXPrismTranslucent", "ZXPrismOpaque"].map((n) => `Model ${n}\n{\n  Path "models/"\n  Model 0 "zxprism.obj"\n  FrameIndex ELEC A 0 0\n}\n`).join("");

// [Doruk-Aksoy] Columns and lamps with the prisms between them in depth, so the sorted pass interleaves sprites and model surfaces.
export function buildModelAtlasPk3() {
  const m = new UdmfMap();
  m.room(0, 0, 512, 512, { heightfloor: 0, heightceiling: 160, texturefloor: "FLOOR4_8", textureceiling: "CEIL3_5", lightlevel: 160 },
    () => ({ side: { texturemiddle: "STARTAN2" } }));
  m.thing({ x: 256, y: 48, angle: 90, type: 1 });
  const row = [THING.Column, PRISMS.translucent, THING.TechLamp, PRISMS.translucent, THING.Column, PRISMS.opaque, THING.HeartColumn, PRISMS.translucent];
  row.forEach((type, i) => m.thing({ x: 140 + i * 32, y: 150 + (i % 3) * 40, angle: 270, type }));
  return pk3([
    { name: "maps/MAP01.wad", data: wad(mapLumps("MAP01", m)) },
    { name: "decorate.txt", data: DECORATE },
    { name: "modeldef.txt", data: MODELDEF },
    { name: "models/zxprism.obj", data: prismObj(8, 24) },
  ]);
}

const AT = { x: 256, y: 48, z: 0, angle: 90, pitch: 0 };

export function judgeLaunch(c, inst, label) {
  return judgeAtlasLaunch(c, label, { at: AT, tag: "modelatlas", what: "model surfaces", missKey: "model",
    drawn: async (cc) => statOf(parseConsoleJson(await cap.exec(cc, "fua_stats json gpu/model_surfaces")), "gpu/model_surfaces", "max") });
}

runScenarioIfMain(import.meta.url, () => ({ name: "modelatlas", wad: buildModelAtlasPk3(), maps: ["MAP01"], sides: SIDES, judgeLaunch }),
  compareEachLaunch);
