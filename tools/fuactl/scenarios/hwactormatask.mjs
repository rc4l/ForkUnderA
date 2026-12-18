// [Doruk-Aksoy] Over-texture fua_Material pairs built before any frame draws them: exit 0 when each is built or left as its material asks.
// [Doruk-Aksoy] Covered: an actor given the material behind the player from a tic on the game thread, never drawn, still has its pair built and no seam is crossed; a fua_Prewarm material is built over the sprite shader as the map loads, though no actor has it, and not over the wall's; a flagged material nobody takes is never built.
//
// usage:  node scenarios/hwactormatask.mjs [port]
import { UdmfMap, wad, pk3, mapLumps } from "../src/udmf.mjs";
import { acsScripts, PCD, callFunc } from "../src/acs.mjs";
import { runScenarioIfMain, compareCounter } from "../src/template.mjs";
import { solid } from "./hwshaderparity.mjs";
import { SHADERS } from "./hwactormatover.mjs";

const OVER = "vec4 Process(vec4 color)\n{\n\treturn vec4(fuaBaseProcess(color).rgb * 0.5, 1.0);\n}\n";

export const GLDEFS = `HardwareShader Sprite ZXBSA0 { Shader "shaders/base.fp" Texture "BaseArt" "ZXRED" Define GAIN = "1.0" }
HardwareShader Texture ZXWALL { Shader "shaders/wall.fp" }
fua_Material "zxtaken" { Shader "shaders/over.fp" fua_OverTextureShader }
fua_Material "zxpre" { Shader "shaders/pre.fp" fua_OverTextureShader fua_Prewarm }
fua_Material "zxidle" { Shader "shaders/idle.fp" fua_OverTextureShader }
`;

const DECORATE = "Actor ZXAskBase 20180\n{\n  Radius 16\n  Height 48\n  +NOGRAVITY\n  +NOINTERACTION\n  States\n  {\n  Spawn:\n    ZXBS A -1\n    Stop\n  }\n}\n";

export const STRINGS = ["zxtaken"];
// [Doruk-Aksoy] The map's open script gives the actor behind the player its material as the level starts.
export const SCRIPTS = [{ open: true, number: 1, code: [...callFunc(24006, [1, 0]), PCD.DROP, PCD.TERMINATE] }];

export const BEHIND = { x: 256, y: 40 };
export const VANTAGES = [{ name: "away", at: { x: 256, y: 100, z: 0, angle: 90, pitch: 0 } }];

export function buildHwActorMatAskPk3() {
  const m = new UdmfMap();
  m.room(0, 0, 512, 512, { heightfloor: 0, heightceiling: 160, texturefloor: "FLOOR4_8", textureceiling: "CEIL3_5", lightlevel: 255 },
    () => ({ side: { texturemiddle: "ZXWALL" } }));
  m.thing({ ...BEHIND, angle: 90, type: 20180, id: 1 });
  m.thing({ x: 256, y: 100, angle: 90, type: 1 });
  return pk3([
    { name: "maps/MAP01.wad", data: wad(mapLumps("MAP01", m, { behavior: acsScripts(SCRIPTS, STRINGS) })) },
    { name: "gldefs.txt", data: GLDEFS },
    { name: "decorate.txt", data: DECORATE },
    { name: "shaders/base.fp", data: SHADERS.base },
    { name: "shaders/wall.fp", data: "vec4 Process(vec4 color)\n{\n\treturn getTexel(vTexCoord.st) * color;\n}\n" },
    ...["over", "pre", "idle"].map((n) => ({ name: `shaders/${n}.fp`, data: OVER })),
    { name: "sprites/ZXBSA0.png", data: solid([128, 128, 128], 48, [24, 48]) },
    { name: "textures/ZXWALL.png", data: solid([96, 96, 96], 64) },
    { name: "graphics/ZXRED.png", data: solid([255, 0, 0], 16) },
  ]);
}

const pairs = (name, field, limit, label) => ({ command: `fua_dg_pairs ${name}`, label, pattern: `${field} (\\d+)`, ...limit });
export const COUNTER = [
  pairs("zxtaken", "landed", { floor: 1 }, "undrawnActorsPairLanded"),
  pairs("zxpre", "landed", { floor: 1 }, "prewarmedPairLanded"),
  pairs("zxpre", "asked", { ceiling: 1 }, "prewarmOverSpritesOnly"),
  pairs("zxidle", "asked", { ceiling: 0 }, "untakenMaterialNotBuilt"),
  // [Doruk-Aksoy] The open script's take runs in a tic on the game thread, which reaches the renderer only through the handoff.
  { command: "fua_seams", label: "noSeamViolations", pattern: "(\\d+) violations", ceiling: 0 },
];

// [Doruk-Aksoy] Long enough for a pair's first build on a cold cache on any renderer.
export const HOLD_TICS = 35 * 8;

runScenarioIfMain(import.meta.url, () => ({ name: "hwactormatask", wad: buildHwActorMatAskPk3(), maps: ["MAP01"],
  vantages: VANTAGES, counter: COUNTER, holdTics: HOLD_TICS }), compareCounter);
