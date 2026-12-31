// [Doruk-Aksoy] Reflections drawn only where they are seen: exit 0 when a frame's passes together cover little of the screen and no pixel differs from drawing each whole, where SSNX MAP16 shaded the full screen for every one of its 110 slivers of glass.
//
// usage:  node scenarios/passcrop.mjs [port]
import os from "node:os";
import path from "node:path";
import { wad, mapLumps, pk3 } from "../src/udmf.mjs";
import { runScenarioIfMain, compareEachLaunch } from "../src/template.mjs";
import { decodePNG, boxDiffMax } from "../src/pngcore.mjs";
import { frozenAB } from "../src/shot.mjs";
import { execSlow } from "../src/telemetry.mjs";
import { parseDynStats } from "../src/costs.mjs";
import * as cap from "../src/capture.mjs";
import { buildMirrorRowMap, VANTAGES as ROW } from "./mirrorrow.mjs";
import { buildMirrorStackMap, VANTAGES as STACK } from "./mirrorstack.mjs";
import { buildRoom, FLOOR_REFLECT, VANTAGES as FLOOR } from "./planemirror.mjs";

// [Doruk-Aksoy] A row of mirrors, stacked rooms in a mirror, mirrors facing each other, a stacked skybox in a mirror and a reflective floor, each with the passes it takes at least and the most screens they may cover, the player's own included.
export const CASES = {
  MAP01: { map: () => buildMirrorRowMap({}), at: ROW[0].at, passes: 17, screens: 1.4 },
  MAP02: { map: () => buildMirrorStackMap({}), at: STACK[1].at, passes: 4, screens: 3.6 },
  MAP03: { map: () => buildMirrorStackMap({ facing: true }), at: STACK[0].at, passes: 10, screens: 3.4 },
  MAP04: { map: () => buildMirrorStackMap({ sky: true }), at: STACK[1].at, passes: 6, screens: 5.4 },
  MAP05: { map: () => buildRoom({ floor_reflect: FLOOR_REFLECT }), at: FLOOR[0].at, passes: 2, screens: 1.9 },
};

export function buildPassCropWad() {
  return pk3(Object.entries(CASES).map(([name, c]) => ({ name: `maps/${name}.wad`, data: wad(mapLumps(name, c.map())) })));
}

// [Doruk-Aksoy] The frame below the console's notify lines, which the cvar changes print.
const JUDGED = [0, 0.07, 1, 1];

export function judgePassCrop(label, { passes, screens, changed, noise }, want) {
  if (screens === null) return { line: `FAIL ${label}: the engine reports no share of the screen its passes cover`, failed: 1 };
  const got = `${passes} passes covering ${screens.toFixed(2)} screens`;
  if (passes < want.passes) return { line: `FAIL ${label}: ${got}, fewer than the ${want.passes} passes this view takes`, failed: 1 };
  if (screens > want.screens) return { line: `FAIL ${label}: ${got}, more than ${want.screens}`, failed: 1 };
  if (!(changed <= noise)) return { line: `FAIL ${label}: ${got}, a pixel off by ${changed} from passes drawn whole, against ${noise} between repeated frames`, failed: 1 };
  return { line: `PASS ${label}: ${got}, the largest pixel difference from passes drawn whole ${changed}`, failed: 0 };
}

export async function judgeLaunch(c, inst, label) {
  const want = CASES[/MAP\d\d/.exec(label)[0]];
  await c.rpc("player.setpos", want.at);
  await cap.waitTics(c, 35);
  const { passes, screens } = parseDynStats(await execSlow(c, "fua_dg_dynstats"));
  const files = await frozenAB(c, { cvar: "fua_dg_passcrop", values: ["0", "1"], at: want.at, outDir: path.join(os.tmpdir(), "fuactl-passcrop"), tag: `passcrop_${label.replace(/\W+/g, "_")}` });
  const [whole, cropped, again] = files.map((f) => decodePNG(f));
  return judgePassCrop(label, { passes, screens, changed: boxDiffMax(whole, cropped, JUDGED, 1), noise: boxDiffMax(whole, again, JUDGED, 1) }, want);
}

runScenarioIfMain(import.meta.url, () => ({ name: "passcrop", wad: buildPassCropWad(), maps: Object.keys(CASES), sides: [{ name: "vk" }], judgeLaunch }), compareEachLaunch);
