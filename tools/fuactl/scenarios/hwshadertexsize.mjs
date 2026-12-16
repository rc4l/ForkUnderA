// [Doruk-Aksoy] GLDEFS shaders calling textureSize and texelFetch on tex and brighttexture, ours against UZDoom: exit 0 when each wall draws the colour its shader makes of the size and texel, which on D3D11 failed once the shader's 2D twin, reading uTex before its extras, was refused for not taking the plain 2D pipeline's bindings.
//
// usage:  node scenarios/hwshadertexsize.mjs [port]
import { UdmfMap, wad, pk3, mapLumps } from "../src/udmf.mjs";
import { runScenarioIfMain, MUTE } from "../src/template.mjs";

const GLDEFS = `HardwareShader Texture "STARTAN2"
{
\tShader "shaders/size.fp"
}
HardwareShader Texture "BRICK1"
{
\tShader "shaders/bright.fp"
}
`;

// [Doruk-Aksoy] One flat colour from tex's size and one fixed texel, so filtering never shows.
const SIZE = `vec4 ProcessTexel()
{
\tivec2 s = textureSize(tex, 0);
\treturn vec4(float(s.x) / 256.0, float(s.y) / 256.0, texelFetch(tex, ivec2(3, 7), 0).r, 1.0);
}
`;

// [Doruk-Aksoy] The brightmap's size and texel read but never shown, as the texture has none in either engine.
const BRIGHT = `vec4 ProcessTexel()
{
\tvec4 t = getTexel(vTexCoord.st);
\tif (textureSize(brighttexture, 0).x < 0 || texelFetch(brighttexture, ivec2(0, 0), 0).a > 2.0) return vec4(0.0, 1.0, 0.0, 1.0);
\treturn vec4(t.g, t.g, 0.0, t.a);
}
`;

export function buildTexSizePk3() {
  const m = new UdmfMap();
  m.room(0, 0, 512, 512, { heightfloor: 0, heightceiling: 160, texturefloor: "FLOOR4_8", textureceiling: "CEIL3_5", lightlevel: 192 },
    (edge) => ({ side: { texturemiddle: edge === "north" ? "STARTAN2" : edge === "south" ? "BRICK1" : "COMPBLUE" } }));
  m.thing({ x: 256, y: 256, angle: 90, type: 1 });
  return pk3([
    { name: "maps/MAP01.wad", data: wad(mapLumps("MAP01", m)) },
    { name: "gldefs.txt", data: GLDEFS },
    { name: "shaders/size.fp", data: SIZE },
    { name: "shaders/bright.fp", data: BRIGHT },
  ]);
}

export const VANTAGES = [
  { name: "north", at: { x: 256, y: 256, z: 0, angle: 90, pitch: 0 } },
  { name: "south", at: { x: 256, y: 256, z: 0, angle: 270, pitch: 0 } },
];

// [Doruk-Aksoy] The shaded wall straight ahead, above the weapon.
export const BOXES = { MAP01: {
  texSize: { vantage: "north", box: [0.3, 0.2, 0.7, 0.6], ceiling: 2 },
  brightSize: { vantage: "south", box: [0.3, 0.2, 0.7, 0.6], ceiling: 2 },
} };

// [Doruk-Aksoy] Pipelines made at launch, so every 2D twin is judged before the first picture rather than whenever its turn comes.
export const SIDES = [{ name: "uz", uzdoom: true }, { name: "vk", launchCvars: { ...MUTE, fua_dg_async_pipelines: 0 } }];

runScenarioIfMain(import.meta.url, () => ({ name: "hwshadertexsize", wad: buildTexSizePk3(), maps: ["MAP01"],
  vantages: VANTAGES, boxes: BOXES, sides: SIDES }));
