// [MGOOOOOO] An MD2 whose texture coordinate table points every corner at one texel while its GL commands hold the right coordinates, as CCBM's Sniper Joe crate is, beside the same model written whole, UZDoom against ours: exit 0 when ours draws the broken one from its GL commands as Zandronum did, like the whole one, and the whole one as UZDoom does.
//
// usage:  node scenarios/md2glcommands.mjs [port]
import { UdmfMap, wad, mapLumps, pk3 } from "../src/udmf.mjs";
import { encodePNG } from "../src/pngcore.mjs";
import { md2 } from "../src/quakemodel.mjs";
import { runScenarioIfMain } from "../src/template.mjs";

export const BLOCK = 20230;

// [MGOOOOOO] A block 32 on each side centred on the actor, each face a quad a b c d drawn as the triangles a b c and a c d, wound as gpumodels' block.
const BOTTOM = [[-16, -16, 0], [16, -16, 0], [16, 16, 0], [-16, 16, 0]];
export const VERTS = [...BOTTOM, ...BOTTOM.map(([x, y]) => [x, y, 32])];
export const QUADS = [[0, 3, 2, 1], [4, 5, 6, 7], [0, 1, 5, 4], [1, 2, 6, 5], [2, 3, 7, 6], [3, 0, 4, 7]];
export const TRIS = QUADS.flatMap(([a, b, c, d]) => [[a, b, c], [a, c, d]]);
// [MGOOOOOO] Each corner's texture coordinate in skin pixels from where it stands, so the checks run round the sides.
export const UVS = VERTS.map(([x, y, z]) => [x + y + 32, z]);
// [MGOOOOOO] The same triangles as GL commands, every other face a strip b c a d and the rest fans a b c d.
export const GL = QUADS.map(([a, b, c, d], i) => (i % 2 ? { fan: [a, b, c, d] } : { strip: [b, c, a, d] }));

// [MGOOOOOO] A 32 by 32 skin of red and yellow checks, 8 across, red at the texel every broken corner points at.
function skin() {
  const rgb = Buffer.alloc(32 * 32 * 3);
  for (let y = 0; y < 32; y++)
    for (let x = 0; x < 32; x++) {
      const at = (y * 32 + x) * 3, odd = ((x >> 3) + (y >> 3)) & 1;
      rgb[at] = 230; rgb[at + 1] = odd ? 210 : 40; rgb[at + 2] = 20;
    }
  return encodePNG(32, 32, rgb);
}

// [MGOOOOOO] `broken` writes every texture coordinate in the table as 0, 0, leaving the GL commands whole.
export function blockMd2({ broken = false } = {}) {
  return md2({ frames: [VERTS], tris: TRIS, uvs: UVS, skinW: 32, skinH: 32, gl: GL, st: broken ? UVS.map(() => [0, 0]) : UVS });
}

// [MGOOOOOO] The block ahead of the player in a bright room.
export function buildMd2GlCommandsPk3({ broken = true } = {}) {
  const m = new UdmfMap();
  m.room(0, 0, 1024, 1024, { heightfloor: 0, heightceiling: 256, texturefloor: "FLOOR4_8", textureceiling: "CEIL3_5", lightlevel: 224 },
    () => ({ side: { texturemiddle: "STARTAN2" } }));
  m.thing({ x: 500, y: 420, angle: 90, type: BLOCK });
  m.thing({ x: 500, y: 150, angle: 90, type: 1 });
  return pk3([
    { name: "maps/MAP01.wad", data: wad(mapLumps("MAP01", m)) },
    { name: "decorate.txt", data: `Actor ZXMd2Block ${BLOCK}\n{\n  Radius 16\n  Height 32\n  +NOGRAVITY\n  +NOINTERACTION\n  States\n  {\n  Spawn:\n    BAR1 A -1\n    Stop\n  }\n}\n` },
    { name: "modeldef.txt", data: 'Model ZXMd2Block\n{\n  Path "models/"\n  Model 0 "block.md2"\n  Skin 0 "zxskin.png"\n  Scale 3.0 3.0 3.0\n  FrameIndex BAR1 A 0 0\n}\n' },
    { name: "models/block.md2", data: blockMd2({ broken }) },
    { name: "models/zxskin.png", data: skin() },
  ]);
}

// [MGOOOOOO] From the south, the block ahead and a little below eye height.
export const VANTAGES = [{ name: "ahead", at: { x: 500, y: 150, z: 0, angle: 90, pitch: 5 } }];

// [MGOOOOOO] Inside the block, 0.42-0.58 across and 0.29-0.57 down; main drew the broken one in the one red texel where the whole one shows its checks.
const BOX = [0.43, 0.3, 0.57, 0.56];
export const BOXES = { MAP01: {
  commands: { box: BOX, pair: ["vk", "vkWhole"], ceiling: 1 },
  uzdoom: { box: BOX, pair: ["uz", "vkWhole"], ceiling: 1 },
} };

// [MGOOOOOO] UZDoom and our second side draw the whole model, our first the broken one.
export const SIDES = [
  { name: "uz", uzdoom: true, wad: buildMd2GlCommandsPk3({ broken: false }) },
  { name: "vk" },
  { name: "vkWhole", wad: buildMd2GlCommandsPk3({ broken: false }) },
];

runScenarioIfMain(import.meta.url, () => ({ name: "md2glcommands", wad: buildMd2GlCommandsPk3(), maps: ["MAP01"],
  vantages: VANTAGES, boxes: BOXES, sides: SIDES }));
