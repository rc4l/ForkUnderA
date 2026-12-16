// [Doruk-Aksoy] A fua_Material's own Texture lines on Vulkan: exit 0 when its shader samples its texture (tiled past 0..1, so wrapping) on a plain sprite, on a sprite whose GLDEFS layers are its own and on a model, alike to a shader drawing the same pattern itself, while an actor drawing the same sprite without the material and the layered sprite's plain actor keep their looks.
//
// usage:  node scenarios/hwactormattextures.mjs [port]
import { UdmfMap, wad, pk3, mapLumps } from "../src/udmf.mjs";
import { acsScripts, PCD, callFunc } from "../src/acs.mjs";
import { kvxBox } from "../src/kvx.mjs";
import { encodePNG } from "../src/pngcore.mjs";
import { runScenarioIfMain, compareSequence } from "../src/template.mjs";
import { solid } from "./hwshaderparity.mjs";

const MAGENTA = "vec4(1.0, 0.0, 1.0, 1.0)", YELLOW = "vec4(1.0, 1.0, 0.0, 1.0)", GREEN = "vec4(0.0, 1.0, 0.0, 1.0)";

// [Doruk-Aksoy] The material's art, magenta left and yellow right, which its shader tiles twice across so the second tile reads past 1.
export const ART_SIZE = 64;
const halves = (n = ART_SIZE) => { const px = Buffer.alloc(n * n * 3); for (let i = 0; i < n * n; i++) px.set((i % n) < n / 2 ? [255, 0, 255] : [255, 255, 0], i * 3); return encodePNG(n, n, px); };

export const SHADERS = {
  // [Doruk-Aksoy] Its art tiled twice; green where textureSize or texelFetch does not find the art as given.
  tex: `vec4 ProcessTexel()
{
\tif (textureSize(MagArt, 0) != ivec2(${ART_SIZE})) return ${GREEN};
\tif (texelFetch(MagArt, ivec2(0, 0), 0).g > 0.5 || texelFetch(MagArt, ivec2(${ART_SIZE - 1}, 0), 0).g < 0.5) return ${GREEN};
\treturn texture(MagArt, vTexCoord.st * vec2(2.0, 1.0));
}
`,
  // [Doruk-Aksoy] The same pattern drawn without a texture, which the textured one must match.
  ref: `vec4 ProcessTexel()
{
\treturn fract(vTexCoord.s * 2.0) < 0.5 ? ${MAGENTA} : ${YELLOW};
}
`,
  green: `vec4 ProcessTexel()\n{\n\treturn ${GREEN};\n}\n`,
  // [Doruk-Aksoy] The layered sprite's own HardwareShader, reading its own Texture layer at the same layer the material's art takes.
  own: "vec4 ProcessTexel()\n{\n\treturn texture(OwnArt, vTexCoord.st);\n}\n",
};

// [Doruk-Aksoy] zxtex's missing image and repeated name are refused with a message, and the lines around them kept.
export const GLDEFS = `HardwareShader Sprite ZXLYA0 { Shader "shaders/own.fp" Texture "OwnArt" "ZXGRN" }
fua_Material "zxtex"
{
\tShader "shaders/tex.fp"
\tTexture "Missing" "ZXNOSUCH"
\tTexture "MagArt" "ZXHALF"
\tTexture "MagArt" "ZXGRN"
\tfua_Uniform float unused = 0.0
}
fua_Material "zxref" { Shader "shaders/ref.fp" }
fua_Material "zxgreen" { Shader "shaders/green.fp" }
`;

// [Doruk-Aksoy] Two sprite classes, the second's sprite shaded by GLDEFS with a layer of its own, and a model.
const actor = (name, num, sprite) => `Actor ${name} ${num}\n{\n  Radius 16\n  Height 48\n  +NOGRAVITY\n  +NOINTERACTION\n  States\n  {\n  Spawn:\n    ${sprite} A -1\n    Stop\n  }\n}\n`;
const DECORATE = [actor("ZXTexPlain", 20150, "ZXAS"), actor("ZXTexLayered", 20151, "ZXLY"), actor("ZXTexModel", 20152, "ELEC")].join("\n");
const MODELDEF = "Model ZXTexModel\n{\n  Path \"models/\"\n  Model 0 \"cube.kvx\"\n  Path \"graphics/\"\n  Skin 0 \"ZXSKIN.png\"\n  Scale 4.0 4.0 4.0\n  FrameIndex ELEC A 0 0\n}\n";

// [Doruk-Aksoy] Left to right: the plain sprite with the material (1) and without (2), the model (5), the layered sprite without (3) and with (4).
export const ROW = [{ tid: 1, type: 20150, x: 96 }, { tid: 2, type: 20150, x: 176 }, { tid: 5, type: 20152, x: 256 }, { tid: 3, type: 20151, x: 336 }, { tid: 4, type: 20151, x: 416 }];

const F = { material: 24006 };
export const STRINGS = ["zxtex", "zxref", "zxgreen", "none"];
const set = (tid, name) => [...callFunc(F.material, [tid, STRINGS.indexOf(name)]), PCD.DROP];
const SHADED = [1, 4, 5];

// [Doruk-Aksoy] Script 1 gives the shaded actors the pattern drawn alone and the layered sprite's plain actor solid green; script 2 gives the shaded ones the textured material and the plain one nothing.
export const SCRIPTS = [
  { open: false, number: 1, code: [...SHADED.flatMap((t) => set(t, "zxref")), ...set(3, "zxgreen"), PCD.TERMINATE] },
  { open: false, number: 2, code: [...SHADED.flatMap((t) => set(t, "zxtex")), ...set(3, "none"), PCD.TERMINATE] },
];

export function buildHwActorMatTexturesPk3() {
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
    { name: "sprites/ZXASA0.png", data: solid([128, 128, 128], 48, [24, 48]) },
    { name: "sprites/ZXLYA0.png", data: solid([128, 128, 128], 48, [24, 48]) },
    { name: "models/cube.kvx", data: kvxBox(8, 8, 8) },
    { name: "graphics/ZXSKIN.png", data: solid([128, 128, 128], 16) },
    { name: "graphics/ZXHALF.png", data: halves() },
    { name: "graphics/ZXGRN.png", data: solid([0, 255, 0], 16) },
  ]);
}

export const VANTAGES = [{ name: "row", at: { x: 256, y: 100, z: 0, angle: 90, pitch: 0 } }];

export const STEPS = [
  { name: "plain", commands: ["crosshair 0", "r_drawplayersprites 0", 1500] },
  { name: "ref", commands: ["puke 1", 800] },
  { name: "tex", commands: ["puke 2", 800] },
];

// [Doruk-Aksoy] Each actor's middle by tid, inside its silhouette at 1280x720 and wide enough to take both colours of a tiled sprite.
export const ACTOR_BOXES = {
  1: [0.2, 0.52, 0.26, 0.62], 2: [0.34, 0.52, 0.39, 0.62], 5: [0.48, 0.56, 0.52, 0.64], 3: [0.61, 0.52, 0.66, 0.62], 4: [0.745, 0.52, 0.8, 0.62],
};
// [Doruk-Aksoy] The checks: what draws, the two steps that must agree there, and how far apart they may be.
export const CHECKS = {
  spriteSamples: { tid: 1, pair: ["ref", "tex"], ceiling: 4 },
  layeredSamplesItsOwn: { tid: 4, pair: ["ref", "tex"], ceiling: 4 },
  modelSamples: { tid: 5, pair: ["ref", "tex"], ceiling: 4 },
  sameSpriteUntouched: { tid: 2, pair: ["plain", "tex"], ceiling: 2 },
  layersKept: { tid: 3, pair: ["ref", "plain"], ceiling: 2 },
  layersKeptBeside: { tid: 3, pair: ["plain", "tex"], ceiling: 2 },
  // [Doruk-Aksoy] And the material changed what it drew, so an agreement is not two plain frames.
  spriteChanged: { tid: 1, pair: ["plain", "tex"], floor: 20 },
  // [Doruk-Aksoy] A model draws with its actor's material at all, which ModelPieceLook wiped before 2026-12-16.
  modelShaded: { tid: 5, pair: ["plain", "ref"], floor: 20 },
};
export const BOXES = { MAP01: Object.fromEntries(Object.entries(CHECKS).map(([name, { tid, ...rest }]) => [name, { box: ACTOR_BOXES[tid], ...rest }])) };

runScenarioIfMain(import.meta.url, () => ({ name: "hwactormattextures", wad: buildHwActorMatTexturesPk3(), maps: ["MAP01"],
  vantages: VANTAGES, steps: STEPS, boxes: BOXES }), compareSequence);
