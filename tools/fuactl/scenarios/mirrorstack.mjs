// [Doruk-Aksoy] Stacked sectors seen in line mirrors, UZDoom against ours: exit 0 when a reflection opens onto the rooms above and below as the room itself does, where the old engine drew none of them.
//
// usage:  node scenarios/mirrorstack.mjs [port]
import { UdmfMap, wad, mapLumps, pk3 } from "../src/udmf.mjs";
import { runScenarioIfMain } from "../src/template.mjs";
import { SPECIAL, THING } from "../src/doomnums.mjs";
import { stack, skyboxRooms } from "./skyboxstack.mjs";

const TECH_PILLAR = 48;
export const DX = 4096, SIZE = 1024, LEVEL_HEIGHT = 256, LEDGE = 300;
const MIRROR = { special: SPECIAL.Line_Mirror };
// [Doruk-Aksoy] The rooms past the player's, each looking nothing like the last, so a reflection of the wrong one is off by far.
export const LEVELS = [
  { texturefloor: "FLAT14", textureceiling: "FLAT14", lightlevel: 255, wall: "COMPBLUE" },
  { texturefloor: "GRASS1", textureceiling: "GRASS1", lightlevel: 255, wall: "SP_HOT1" },
];
export const SQUARE = [[0, 0], [0, SIZE], [SIZE, SIZE], [SIZE, 0]];
// [Doruk-Aksoy] The same room with its north-east corner cut off, the cut being the mirror.
export const CUT = [[0, 0], [0, SIZE], [512, SIZE], [SIZE, 512], [SIZE, 0]];

// [Doruk-Aksoy] A room round `outline` moved east by `dx`, its edge k a mirror when mirrors has k.
function roomRound(m, outline, dx, sector, wall, mirrors = []) {
  const s = m.sector(sector);
  outline.forEach(([x, y], k) => {
    const [x2, y2] = outline[(k + 1) % outline.length];
    m.wall(x + dx, y, x2 + dx, y2, s, { texturemiddle: wall }, mirrors.includes(k) ? MIRROR : {});
  });
}

// [Doruk-Aksoy] The player's room, or a ledge over a pit when the stack is below, the pit's far wall being the mirror.
function ledgeOverPit(m) {
  const look = { heightceiling: 640, texturefloor: "FLOOR4_8", textureceiling: "CEIL3_5", lightlevel: 192 }, side = { texturemiddle: "STARTAN2" };
  const high = m.sector({ ...look, heightfloor: 256 }), pit = m.sector({ ...look, heightfloor: 0 });
  m.wall(0, 0, 0, LEDGE, high, side);
  m.wall(SIZE, LEDGE, SIZE, 0, high, side);
  m.wall(SIZE, 0, 0, 0, high, side);
  m.opening(0, LEDGE, SIZE, LEDGE, high, pit, {}, { texturebottom: "STARTAN2" });
  m.wall(0, LEDGE, 0, SIZE, pit, side);
  m.wall(0, SIZE, SIZE, SIZE, pit, side, MIRROR);
  m.wall(SIZE, SIZE, SIZE, LEDGE, pit, side);
}

// [Doruk-Aksoy] `levels` rooms stacked over the player's mirrored one, or under it when below; the mirror across a cut corner when cut, on both ends when facing; or none stacked, and a skybox that is, when sky.
export function buildMirrorStackMap({ levels = 1, below = false, cut = false, facing = false, sky = false }) {
  const m = new UdmfMap();
  const outline = cut ? CUT : SQUARE;
  if (below) ledgeOverPit(m);
  else roomRound(m, outline, 0, { heightfloor: 0, heightceiling: LEVEL_HEIGHT, texturefloor: "FLOOR4_8", textureceiling: sky ? "F_SKY1" : "CEIL3_5", lightlevel: 192 },
    "STARTAN2", cut ? [2] : facing ? [1, 3] : [1]);
  if (sky) skyboxRooms(m, { up: true });
  else LEVELS.slice(0, levels).forEach(({ wall, ...look }, i) => {
    const heightfloor = below ? -(i + 1) * LEVEL_HEIGHT : (i + 1) * LEVEL_HEIGHT;
    roomRound(m, outline, (i + 1) * DX, { ...look, heightfloor, heightceiling: heightfloor + LEVEL_HEIGHT }, wall);
    // [Doruk-Aksoy] Both anchors past the ledge, the pit alone being stacked.
    const near = i * DX + 64 + 64 * i, far = near + DX;
    stack(m, 1 + i, below ? far : near, below ? near : far, below ? SIZE - 64 : 64);
  });
  // [Doruk-Aksoy] Off the room's middle, so a reflection the wrong way round shows it on the other side.
  if (!sky) m.thing({ x: DX + 300, y: 700, angle: 90, type: TECH_PILLAR });
  m.thing({ x: 440, y: 200, angle: 90, type: 1 });
  return m;
}

// [Doruk-Aksoy] One room above, one below, two above, a slanted mirror, two facing ones, and a stacked skybox in a mirror.
export const CASES = { MAP01: {}, MAP02: { below: true }, MAP03: { levels: 2 }, MAP04: { cut: true }, MAP05: { facing: true }, MAP06: { sky: true } };

export function buildMirrorStackWad() {
  return pk3(Object.entries(CASES).map(([map, c]) => ({ name: `maps/${map}.wad`, data: wad(mapLumps(map, buildMirrorStackMap(c))) })));
}

// [Doruk-Aksoy] Level with the mirror's middle, near enough that it fills the frame, and into the pit's from the ledge.
export const VANTAGES = [
  { name: "square", at: { x: 440, y: 640, z: 0, angle: 90, pitch: -12 } },
  { name: "aslant", at: { x: 440, y: 640, z: 0, angle: 65, pitch: -12 } },
  { name: "pit", at: { x: 440, y: 280, z: 256, angle: 90, pitch: 16 } },
  { name: "pit-aslant", at: { x: 440, y: 280, z: 256, angle: 70, pitch: 16 } },
];
// [Doruk-Aksoy] The part of the frame the mirror fills, its ceiling or its pit's floor included.
export const BOXES = Object.fromEntries(Object.entries(CASES).map(([map, { below }]) =>
  [map, Object.fromEntries((below ? ["pit", "pit-aslant"] : ["square", "aslant"]).map((v) => [v, { box: below ? [0.02, 0.3, 0.98, 0.75] : [0.02, 0.05, 0.98, 0.6], ceiling: 1.5, vantage: v }]))]));

runScenarioIfMain(import.meta.url, () => ({ name: "mirrorstack", wad: buildMirrorStackWad(), maps: Object.keys(CASES), vantages: VANTAGES, boxes: BOXES }));
