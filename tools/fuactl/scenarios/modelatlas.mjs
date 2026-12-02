// [Doruk-Aksoy] Translucent and opaque OBJ prisms standing among sprites, on the path with a binding per material: exit 0 when every model surface drew from the sprite atlas
// (its UVs moved onto the page by the vertex shader) and the atlas changed the frame no more than repeating it does, as Complex Doom's tracer models among its sprites need.
//
// usage:  node scenarios/modelatlas.mjs [port], or fuactl scenarios modelatlas [--opengl]
import os from "node:os";
import path from "node:path";
import { UdmfMap, wad, mapLumps, pk3 } from "../src/udmf.mjs";
import { runScenarioIfMain, compareEachLaunch } from "../src/template.mjs";
import { decodePNG, abDiff } from "../src/pngcore.mjs";
import { frozenAB } from "../src/shot.mjs";
import { THING } from "../src/doomnums.mjs";
import * as cap from "../src/capture.mjs";
import { parseConsoleJson } from "../src/telemetry.mjs";
import { statOf } from "./ticoverload.mjs";
import { prismObj } from "./objmodel.mjs";
import { SIDES } from "./spriteatlas.mjs";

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
const MISSES = /missed: (\d+) refused, (\d+) model/;
const ATLAS_DRAWS = /sprite atlas on: (\d+) draws from it/;

// [Doruk-Aksoy] The verdict: model surfaces drawn, none of them off the atlas, sprites on it, and the atlas changing the frame no more than repeating it does.
export function judgeModelAtlas(label, { surfaces, modelMisses, atlasDraws, changed, noise }) {
  if (!(surfaces > 0)) return { line: `FAIL ${label}: no model surface drew`, failed: 1 };
  if (!(atlasDraws > 0)) return { line: `FAIL ${label}: nothing drew from the atlas`, failed: 1 };
  if (modelMisses !== 0) return { line: `FAIL ${label}: ${modelMisses} model surfaces kept bindings of their own`, failed: 1 };
  if (!(changed <= Math.max(noise, 0.01))) return { line: `FAIL ${label}: the atlas changed the frame by ${changed.toFixed(4)} against a noise of ${noise.toFixed(4)}`, failed: 1 };
  return { line: `PASS ${label}: ${surfaces} model surfaces among ${atlasDraws} draws from the atlas, the frame ${changed.toFixed(4)} apart against ${noise.toFixed(4)} of noise`, failed: 0 };
}

export async function judgeLaunch(c, inst, label) {
  await cap.exec(c, "fua_dg_spriteatlas 1");
  await c.rpc("player.setpos", { ...AT });
  await cap.waitTics(c, 35);
  const stats = await cap.exec(c, "fua_dg_dynstats", { quietMs: 400 });
  const misses = MISSES.exec(stats), draws = ATLAS_DRAWS.exec(stats);
  const surfaces = statOf(parseConsoleJson(await cap.exec(c, "fua_stats json gpu/model_surfaces")), "gpu/model_surfaces", "max");
  const files = await frozenAB(c, { cvar: "fua_dg_spriteatlas", values: ["0", "1"], at: AT, outDir: path.join(os.tmpdir(), "fuactl-modelatlas"), tag: `modelatlas_${label.replace(/\W+/g, "_")}` });
  if (files.some((f) => !f)) return { line: `FAIL ${label}: a capture came back empty`, failed: 1 };
  const [A, B, A2] = files.map((f) => decodePNG(f));
  return judgeModelAtlas(label, { surfaces, modelMisses: misses ? Number(misses[2]) : NaN, atlasDraws: draws ? Number(draws[1]) : 0, ...abDiff(A, B, A2, [0, 0.05, 1, 0.75]) });
}

runScenarioIfMain(import.meta.url, () => ({ name: "modelatlas", wad: buildModelAtlasPk3(), maps: ["MAP01"], sides: SIDES, judgeLaunch }),
  compareEachLaunch);
