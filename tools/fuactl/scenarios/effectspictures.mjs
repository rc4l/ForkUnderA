// [Doruk-Aksoy] FUA_EFFECT (features/effects) drawn: exit 0 when effects the pool holds, added, translucent, scaled, fading and animating, are pictured as their actors are
// [Doruk-Aksoy] with fua_effects off, at the same tics, and the room without them is pictured otherwise; MAP02's effect draws with its class's GLDEFS fua_Material.
//
// usage:  node scenarios/effectspictures.mjs [port]
import { UdmfMap, wad, mapLumps, pk3 } from "../src/udmf.mjs";
import { runScenarioIfMain, MUTE } from "../src/template.mjs";
import { SHADERS } from "./hwactormaterials.mjs";

const NUM = { add: 20520, ghost: 20521, big: 20522, fade: 20523, shaded: 20524 };
const effect = (head, props, states) => `actor ${head}\n{\n\tFUA_EFFECT\n\t+NOINTERACTION\n${props.map((p) => `\t${p}\n`).join("")}\tStates\n\t{\n\tSpawn:\n${states.map((s) => `\t\t${s}\n`).join("")}\t}\n}\n`;

export const DECORATE = [
  effect(`ZxFxAdd ${NUM.add}`, ["RenderStyle Add"], ["BAL1 AB 4", "Loop"]),
  effect(`ZxFxGhost ${NUM.ghost}`, ["RenderStyle Translucent", "Alpha 0.5"], ["BAL2 AB 6", "Loop"]),
  effect(`ZxFxBig ${NUM.big}`, ["Scale 2.0"], ["BAL7 A 3", "BAL7 B 3 A_SetRoll(30)", "Loop"]),
  effect(`ZxFxFade ${NUM.fade}`, ["RenderStyle Translucent", "Alpha 1.0"], ["BAL1 A 1 A_FadeTo(0.3, 0.02)", "Loop"]),
  effect(`ZxFxShaded ${NUM.shaded}`, ["Scale 3.0", 'fua_Material "zxfxgreen"'], ["BAL1 AB 4", "Loop"]),
].join("");

export const GLDEFS = `fua_Material "zxfxgreen" { Shader "shaders/zxfxgreen.fp" }\n`;

// [Doruk-Aksoy] One room, the player at its west end facing the effects floating 32 over the floor in a row at x 320.
export function buildMap(withEffects = true, map = "MAP01") {
  const m = new UdmfMap();
  m.room(0, 0, 640, 512, { heightfloor: 0, heightceiling: 160, texturefloor: "FLOOR4_8", textureceiling: "CEIL3_5", lightlevel: 160 },
    () => ({ side: { texturemiddle: "STARTAN2" } }));
  m.thing({ x: 64, y: 256, angle: 0, type: 1 });
  const row = map === "MAP02" ? [[NUM.shaded, 256]] : [[NUM.add, 176], [NUM.ghost, 224], [NUM.big, 288], [NUM.fade, 336]];
  if (withEffects) row.forEach(([type, y]) => m.thing({ x: 320, y, height: 32, angle: 0, type }));
  return m;
}

export const MAPS = ["MAP01", "MAP02"];

export const buildPk3 = (withEffects = true) => pk3([
  ...MAPS.map((map) => ({ name: `maps/${map}.wad`, data: wad(mapLumps(map, buildMap(withEffects, map))) })),
  { name: "decorate.txt", data: DECORATE },
  { name: "gldefs.txt", data: GLDEFS },
  { name: "shaders/zxfxgreen.fp", data: SHADERS.green },
]);

export const VANTAGES = [{ name: "row", at: { x: 64, y: 256, z: 0, angle: 0, pitch: 0 } }];

// [Doruk-Aksoy] Where the row stands in the frame.
const ROW = [0.2, 0.25, 0.8, 0.75];
// [Doruk-Aksoy] Where MAP02's one effect stands in the frame.
const SHADED = [0.4, 0.3, 0.6, 0.7];
export const BOXES = { MAP01: {
  // [Doruk-Aksoy] The pool's effects drawn as their actors are, 0.00 to 0.07 measured as between two launches of one side, where leaving them out gives 0.70.
  same: { box: ROW, ceiling: 0.25 },
  // [Doruk-Aksoy] And they are drawn at all: 0.70 measured against the room without them.
  drawn: { box: ROW, pair: ["on", "bare"], floor: 0.35 },
}, MAP02: {
  // [Doruk-Aksoy] The pool's effect drawn with its class's material where its actor is, which a record without it fails on Vulkan.
  same: { box: SHADED, ceiling: 0.25 },
  drawn: { box: SHADED, pair: ["on", "bare"], floor: 0.35 },
} };

// [Doruk-Aksoy] fua_effects on and off from the command line, since adoption starts at the first tic, and the room with none.
export const SIDES = [
  { name: "on", launchCvars: { ...MUTE, fua_effects: 1 } },
  { name: "off", launchCvars: { ...MUTE, fua_effects: 0 } },
  { name: "bare", launchCvars: { ...MUTE, fua_effects: 1 }, wad: buildPk3(false) },
];

runScenarioIfMain(import.meta.url, () => ({ name: "effectspictures", wad: buildPk3(), maps: MAPS, vantages: VANTAGES, boxes: BOXES, sides: SIDES, pinTics: true }));
