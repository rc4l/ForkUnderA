// [Doruk-Aksoy] An over-texture fua_Material (fua_OverTextureShader, experimental): exit 0 when each actor draws as a reference material drawing the expected look alone does.
// [Doruk-Aksoy] Covered: a material over a sprite's own HardwareShader, both naming the same helpers, macro and global; one over a plain sprite; one over a model skin's shader; a pair that cannot compile; and one past the shared Texture layers.
// [Doruk-Aksoy] The last two draw their material alone without the base, and the game goes on.
// [Doruk-Aksoy] While a pair builds an actor keeps its last look over the sprite, or draws the sprite's own shader when it had none.
//
// usage:  node scenarios/hwactormatover.mjs [port]
import { UdmfMap, wad, pk3, mapLumps } from "../src/udmf.mjs";
import { acsScripts, PCD, callFunc } from "../src/acs.mjs";
import { kvxBox } from "../src/kvx.mjs";
import { runScenarioIfMain, compareSequence } from "../src/template.mjs";
import { solid } from "./hwshaderparity.mjs";

const BLUE = "vec4(0.0, 0.0, 1.0, 1.0)", GREEN = "vec4(0.0, 1.0, 0.0, 1.0)";

export const SHADERS = {
  // [Doruk-Aksoy] The sprite's and the skin's own shader: red from its own Texture line, through a helper, a macro its GLDEFS Define gives and a global, each also named by the material, any other's darkening it.
  base: `uniform float timer;
#ifndef GAIN
#define GAIN 3.0
#endif
const float tint = 1.0;
float hash12(vec2 p) { return 1.0; }
vec4 Process(vec4 color)
{
\treturn vec4(texture(BaseArt, vTexCoord.st).rgb / GAIN * hash12(vTexCoord.st) * tint, 1.0);
}
`,
  // [Doruk-Aksoy] The base's red and green with blue from its own Texture line, through its own helper, macro and global, any other's darkening it; the same everywhere, so a model's coordinates do not matter.
  over: `uniform float timer;
#define GAIN 9.0
const float tint = 0.25;
float hash12(vec2 p) { return 0.25; }
vec4 Process(vec4 color)
{
\tvec4 base = fuaBaseProcess(color);
\treturn vec4(base.rg, texture(EdgeArt, vTexCoord.st).b * 0.0625 / (hash12(vTexCoord.st) * tint) * GAIN / 9.0, base.a);
}
`,
  // [Doruk-Aksoy] No Texture lines, its size read through tex alone (Direct3D refused such a program before #725); green where tex has no size.
  size: `vec4 Process(vec4 color)
{
\tif (textureSize(tex, 0).x < 1) return ${GREEN};
\treturn vTexCoord.t < 0.5 ? ${BLUE} : fuaBaseProcess(color);
}
`,
  // [Doruk-Aksoy] Compiles alone but not over a base, where FUA_OVER_TEXTURE_SHADER calls what does not exist.
  broken: `vec4 Process(vec4 color)
{
#ifdef FUA_OVER_TEXTURE_SHADER
\treturn fuaNoSuchFunction(color);
#endif
\treturn vTexCoord.t < 0.5 ? ${BLUE} : fuaBaseProcess(color);
}
`,
  // [Doruk-Aksoy] Four Texture lines, which with the wide base's five are past the 8 custom layers.
  wide: `vec4 Process(vec4 color)
{
\treturn vTexCoord.t < 0.5 ? vec4(texture(W1, vTexCoord.st).rgb, 1.0) : fuaBaseProcess(color);
}
`,
  base5: `vec4 Process(vec4 color)
{
\treturn vec4(texture(B1, vTexCoord.st).rgb, 1.0);
}
`,
  // [Doruk-Aksoy] The references, plain materials: the base's red with the material's blue, and blue over the plain lit texel.
  want: `vec4 Process(vec4 color)\n{\n\treturn vec4(1.0, 0.0, 1.0, 1.0);\n}\n`,
  wantplain: `vec4 Process(vec4 color)\n{\n\treturn vTexCoord.t < 0.5 ? ${BLUE} : getTexel(vTexCoord.st) * color;\n}\n`,
};

const BASE = `{ Shader "shaders/base.fp" Texture "BaseArt" "ZXRED" Define GAIN = "1.0" }`;
export const GLDEFS = `HardwareShader Sprite ZXBSA0 ${BASE}
HardwareShader ZXSKIN ${BASE}
HardwareShader Sprite ZXWDA0 { Shader "shaders/base5.fp" Texture "B1" "ZXRED" Texture "B2" "ZXRED" Texture "B3" "ZXRED" Texture "B4" "ZXRED" Texture "B5" "ZXRED" }
fua_Material "zxover" { Shader "shaders/over.fp" fua_OverTextureShader Texture "EdgeArt" "ZXBLUE" }
fua_Material "zxsize" { Shader "shaders/size.fp" fua_OverTextureShader }
fua_Material "zxbroken" { Shader "shaders/broken.fp" fua_OverTextureShader }
fua_Material "zxwide" { Shader "shaders/wide.fp" fua_OverTextureShader Texture "W1" "ZXBLUE" Texture "W2" "ZXBLUE" Texture "W3" "ZXBLUE" Texture "W4" "ZXBLUE" }
fua_Material "zxwant" { Shader "shaders/want.fp" }
fua_Material "zxwantplain" { Shader "shaders/wantplain.fp" }
`;

const actor = (name, num, sprite) => `Actor ${name} ${num}\n{\n  Radius 16\n  Height 48\n  +NOGRAVITY\n  +NOINTERACTION\n  States\n  {\n  Spawn:\n    ${sprite} A -1\n    Stop\n  }\n}\n`;
const DECORATE = [actor("ZXOverBase", 20170, "ZXBS"), actor("ZXOverPlain", 20171, "ZXPL"), actor("ZXOverModel", 20172, "ELEC"), actor("ZXOverWide", 20173, "ZXWD")].join("\n");
const MODELDEF = "Model ZXOverModel\n{\n  Path \"models/\"\n  Model 0 \"cube.kvx\"\n  Path \"graphics/\"\n  Skin 0 \"ZXSKIN.png\"\n  Scale 4.0 4.0 4.0\n  FrameIndex ELEC A 0 0\n}\n";

// [Doruk-Aksoy] Left to right, each actor with the material it takes over its base, the reference it must match and any look it holds while the pair is built, the last first shaded with its pair.
export const ROW = [
  { tid: 1, type: 20170, x: 40, over: "zxover", want: "zxwant", before: "zxwantplain" },
  { tid: 2, type: 20170, x: 112 },
  { tid: 3, type: 20171, x: 184, over: "zxsize", want: "zxwantplain" },
  { tid: 4, type: 20172, x: 256, over: "zxover", want: "zxwant", before: "zxwantplain" },
  { tid: 5, type: 20170, x: 328, over: "zxbroken", want: "zxwantplain" },
  { tid: 6, type: 20173, x: 400, over: "zxwide", want: "zxwantplain" },
  { tid: 7, type: 20170, x: 472, over: "zxover" },
];

const F = { material: 24006 };
export const STRINGS = ["zxover", "zxsize", "zxbroken", "zxwide", "zxwant", "zxwantplain"];
const set = (tid, name) => [...callFunc(F.material, [tid, STRINGS.indexOf(name)]), PCD.DROP];
const takes = (which) => ROW.filter((a) => a[which]).flatMap((a) => set(a.tid, a[which]));

// [Doruk-Aksoy] Script 1 gives each actor its reference, script 2 its over-texture material, script 3 a look unlike the pair's to hold.
export const SCRIPTS = [
  { open: false, number: 1, code: [...takes("want"), PCD.TERMINATE] },
  { open: false, number: 2, code: [...takes("over"), PCD.TERMINATE] },
  { open: false, number: 3, code: [...takes("before"), PCD.TERMINATE] },
];

export function buildHwActorMatOverPk3() {
  const m = new UdmfMap();
  m.room(0, 0, 512, 512, { heightfloor: 0, heightceiling: 160, texturefloor: "FLOOR4_8", textureceiling: "CEIL3_5", lightlevel: 255 },
    () => ({ side: { texturemiddle: "BROWN1" } }));
  for (const a of ROW) m.thing({ x: a.x, y: 320, angle: 270, type: a.type, id: a.tid });
  m.thing({ x: 256, y: 100, angle: 90, type: 1 });
  return pk3([
    { name: "maps/MAP01.wad", data: wad(mapLumps("MAP01", m, { behavior: acsScripts(SCRIPTS, STRINGS) })) },
    { name: "gldefs.txt", data: GLDEFS },
    { name: "decorate.txt", data: DECORATE },
    { name: "modeldef.txt", data: MODELDEF },
    ...Object.entries(SHADERS).map(([name, src]) => ({ name: `shaders/${name}.fp`, data: src })),
    { name: "sprites/ZXBSA0.png", data: solid([128, 128, 128], 48, [24, 48]) },
    { name: "sprites/ZXPLA0.png", data: solid([128, 128, 128], 48, [24, 48]) },
    { name: "sprites/ZXWDA0.png", data: solid([128, 128, 128], 48, [24, 48]) },
    { name: "models/cube.kvx", data: kvxBox(8, 8, 8) },
    { name: "graphics/ZXSKIN.png", data: solid([128, 128, 128], 16) },
    { name: "graphics/ZXRED.png", data: solid([255, 0, 0], 16) },
    { name: "graphics/ZXBLUE.png", data: solid([0, 0, 255], 16) },
  ]);
}

export const VANTAGES = [{ name: "row", at: { x: 256, y: 100, z: 0, angle: 90, pitch: 0 } }];

export const STEPS = [
  { name: "plain", commands: ["crosshair 0", "r_drawplayersprites 0", 1500] },
  { name: "want", commands: ["puke 1", 800] },
  { name: "before", commands: ["puke 3", 800] },
  { name: "held", commands: ["fua_dg_pair_hold 1", "puke 2", 800] },
  { name: "over", commands: ["fua_dg_pair_hold 0", 1500] },
  // [Doruk-Aksoy] The SPIR-V optimizer flipped mid-session, which drops every pipeline, pair build and kept look for the pairs to be built again.
  { name: "flipped", commands: ["toggle fua_dg_spirv_optimize", 3000] },
];

// [Doruk-Aksoy] Each actor's middle at 1280x720, both halves of a sprite inside it; the model is shorter and lower.
const boxAt = (x, model) => { const c = 0.5 + ((x - 256) / 220) * (482 / 1280); return model ? [c - 0.02, 0.56, c + 0.02, 0.64] : [c - 0.025, 0.5, c + 0.025, 0.61]; };
export const ACTOR_BOXES = Object.fromEntries(ROW.map((a) => [a.tid, boxAt(a.x, a.type === 20172)]));

export const CHECKS = {
  overSprite: { tid: 1, pair: ["want", "over"], ceiling: 4 },
  overPlainSprite: { tid: 3, pair: ["want", "over"], ceiling: 4 },
  overModel: { tid: 4, pair: ["want", "over"], ceiling: 4 },
  brokenDrawsAlone: { tid: 5, pair: ["want", "over"], ceiling: 4 },
  wideDrawsAlone: { tid: 6, pair: ["want", "over"], ceiling: 4 },
  baseUntouched: { tid: 2, pair: ["plain", "over"], ceiling: 2 },
  // [Doruk-Aksoy] And the materials changed what was drawn, so an agreement is not two unshaded frames.
  spriteChanged: { tid: 1, pair: ["plain", "over"], floor: 20 },
  plainChanged: { tid: 3, pair: ["plain", "over"], floor: 20 },
  modelChanged: { tid: 4, pair: ["plain", "over"], floor: 20 },
  // [Doruk-Aksoy] While its pair is held back (fua_dg_pair_hold) an actor keeps its last look, and one first seen then draws its sprite's own shader.
  spriteKeepsLook: { tid: 1, pair: ["before", "held"], ceiling: 4 },
  modelKeepsLook: { tid: 4, pair: ["before", "held"], ceiling: 4 },
  spriteHeldBack: { tid: 1, pair: ["held", "over"], floor: 20 },
  modelHeldBack: { tid: 4, pair: ["held", "over"], floor: 20 },
  freshDrawsItsOwn: { tid: 7, pair: ["plain", "held"], ceiling: 4 },
  freshTakesPair: { tid: 7, pair: ["held", "over"], floor: 20 },
  spriteAfterFlip: { tid: 1, pair: ["over", "flipped"], ceiling: 4 },
  modelAfterFlip: { tid: 4, pair: ["over", "flipped"], ceiling: 4 },
  freshAfterFlip: { tid: 7, pair: ["over", "flipped"], ceiling: 4 },
};
export const BOXES = { MAP01: Object.fromEntries(Object.entries(CHECKS).map(([name, { tid, ...rest }]) => [name, { box: ACTOR_BOXES[tid], ...rest }])) };

runScenarioIfMain(import.meta.url, () => ({ name: "hwactormatover", wad: buildHwActorMatOverPk3(), maps: ["MAP01"],
  vantages: VANTAGES, steps: STEPS, boxes: BOXES }), compareSequence);
