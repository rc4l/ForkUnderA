// [Doruk-Aksoy] A skybox whose floor or ceiling opens onto a stacked room, UZDoom against ours: exit 0 when the sky shows that room, as SSNX MAP10's city shows the ground it stands on, where the old engine showed plain sky.
//
// usage:  node scenarios/skyboxstack.mjs [port]
import { UdmfMap, wad, mapLumps, pk3 } from "../src/udmf.mjs";
import { runScenarioIfMain } from "../src/template.mjs";
import { THING } from "../src/doomnums.mjs";

const TECH_PILLAR = 48;
export const SKY_X = 4000, DX = 2000, SIZE = 1024;
// [Doruk-Aksoy] The skybox's room and those it opens onto, each DX east of the last and looking nothing like it.
export const LEVELS = [
  { texturefloor: "FLOOR0_1", textureceiling: "CEIL5_1", lightlevel: 255, wall: "BRICK1" },
  { texturefloor: "FLAT14", textureceiling: "FLAT14", lightlevel: 224, wall: "COMPBLUE" },
  { texturefloor: "GRASS1", textureceiling: "GRASS1", lightlevel: 255, wall: "SP_HOT1" },
];
export const LEVEL_HEIGHT = 256;
const STAND = { heightfloor: 256, texturefloor: "FLOOR4_8", lightlevel: 192 };
const PLAIN = { texturemiddle: "STARTAN2" };

// [Doruk-Aksoy] A stack from the room at lowX up to the one at highX.
export function stack(m, tid, lowX, highX, y = 64) {
  m.thing({ x: lowX, y, angle: 0, type: THING.LowerStackLookOnly, id: tid });
  m.thing({ x: highX, y, angle: 0, type: THING.UpperStackLookOnly, id: tid });
}

// [Doruk-Aksoy] A ledge over a sunken strip with a low sky, so the sky is seen well below the eye.
function ledge(m) {
  const high = m.sector({ ...STAND, heightceiling: 640, textureceiling: "F_SKY1" });
  const low = m.sector({ ...STAND, heightfloor: 0, heightceiling: 64, textureceiling: "F_SKY1" });
  m.wall(0, 0, 0, 512, high, PLAIN);
  m.wall(SIZE, 512, SIZE, 0, high, PLAIN);
  m.wall(SIZE, 0, 0, 0, high, PLAIN);
  m.opening(0, 512, SIZE, 512, high, low, {}, { texturebottom: "STARTAN2" });
  m.wall(0, 512, 0, 768, low, PLAIN);
  m.wall(0, 768, SIZE, 768, low, PLAIN);
  m.wall(SIZE, 768, SIZE, 512, low, PLAIN);
}

// [Doruk-Aksoy] Two halves under a sky-lit attic seen through a stacked ceiling, the east one open to the sky itself when openEast.
function underAttic(m, openEast) {
  const covered = { ...STAND, heightceiling: 512, textureceiling: "CEIL3_5" };
  const west = m.sector(covered), east = m.sector(openEast ? { ...covered, textureceiling: "F_SKY1" } : covered);
  const mid = SIZE / 2;
  m.wall(0, 0, 0, 768, west, PLAIN);
  m.wall(0, 768, mid, 768, west, PLAIN);
  m.wall(mid, 0, 0, 0, west, PLAIN);
  m.opening(mid, 768, mid, 0, west, east);
  m.wall(mid, 768, SIZE, 768, east, PLAIN);
  m.wall(SIZE, 768, SIZE, 0, east, PLAIN);
  m.wall(SIZE, 0, mid, 0, east, PLAIN);
  m.room(-DX, 0, -DX + SIZE, 768, { ...STAND, heightfloor: 512, heightceiling: 576, textureceiling: "F_SKY1" }, () => ({ side: { texturemiddle: "WOOD1" } }));
  stack(m, 1, 64, 64 - DX);
  if (!openEast) stack(m, 2, mid + 64, mid + 64 - DX);
}

// [Doruk-Aksoy] `levels` rooms of a skybox, each opening onto the next below it, or above it when up; its viewpoint turned by `turn`.
export function skyboxRooms(m, { levels = 2, up = false, turn = 0 }) {
  LEVELS.slice(0, levels).forEach(({ wall, ...look }, i) => {
    const x = SKY_X + i * DX, heightfloor = up ? i * LEVEL_HEIGHT : 0 - i * LEVEL_HEIGHT;
    m.room(x, 0, x + SIZE, SIZE, { ...look, heightfloor, heightceiling: heightfloor + LEVEL_HEIGHT }, () => ({ side: { texturemiddle: wall } }));
    if (i > 0) stack(m, 10 + i, (up ? x - DX : x) + 64 * i, (up ? x : x - DX) + 64 * i);
  });
  // [Doruk-Aksoy] Off the room's middle, so a view from the wrong place or turned the wrong way is off too.
  m.thing({ x: SKY_X + 400, y: 420, height: 128, angle: turn, type: THING.SkyViewpoint });
  m.thing({ x: SKY_X + DX + 480, y: 700, angle: 90, type: TECH_PILLAR });
}

// [Doruk-Aksoy] A skybox of skyboxRooms over the player, who stands on a ledge or under an attic when `attic`, half of it open when "half".
export function buildSkyboxStackMap({ levels = 2, up = false, turn = 0, attic = false }) {
  const m = new UdmfMap();
  if (attic) underAttic(m, attic === "half"); else ledge(m);
  skyboxRooms(m, { levels, up, turn });
  m.thing({ x: 440, y: 256, angle: 90, type: 1 });
  return m;
}

// [Doruk-Aksoy] One stack below, two, one seen by a turned viewpoint, one above, and that one with the sky seen through the player's own stacked ceiling alone and beside open sky.
export const CASES = { MAP01: {}, MAP02: { levels: 3 }, MAP03: { turn: 90 }, MAP04: { up: true, attic: true }, MAP05: { up: true, attic: "half" } };

export function buildSkyboxStackWad() {
  return pk3(Object.entries(CASES).map(([map, c]) => ({ name: `maps/${map}.wad`, data: wad(mapLumps(map, buildSkyboxStackMap(c))) })));
}

export const VANTAGES = [
  { name: "down", at: { x: 440, y: 470, z: 256, angle: 90, pitch: 14 } },
  { name: "down-aslant", at: { x: 440, y: 470, z: 256, angle: 60, pitch: 14 } },
  { name: "up", at: { x: 440, y: 256, z: 256, angle: 90, pitch: -50 } },
  { name: "up-aslant", at: { x: 440, y: 256, z: 256, angle: 60, pitch: -50 } },
];
// [Doruk-Aksoy] The part of the frame the sky fills: down past the low wall's top from the ledge, and up through the ceiling under the attic.
export const BOXES = Object.fromEntries(Object.entries(CASES).map(([map, { up }]) =>
  [map, Object.fromEntries((up ? ["up", "up-aslant"] : ["down", "down-aslant"]).map((v) => [v, { box: up ? [0.02, 0.05, 0.98, 0.6] : [0.02, 0.05, 0.98, 0.75], ceiling: 1.5, vantage: v }]))]));

runScenarioIfMain(import.meta.url, () => ({ name: "skyboxstack", wad: buildSkyboxStackWad(), maps: Object.keys(CASES), vantages: VANTAGES, boxes: BOXES }));
