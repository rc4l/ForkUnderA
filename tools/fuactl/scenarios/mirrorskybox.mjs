// [Doruk-Aksoy] A skybox seen in a line mirror (MAP01) and a line mirror standing in a skybox (MAP02), UZDoom against ours: exit 0 when a mirror shows the skybox as its own reflected view sees it, and a skybox's mirror reflects the skybox, as SSNX MAP16's city of mirrored towers does.
//
// usage:  node scenarios/mirrorskybox.mjs [port]
import { UdmfMap, wad, mapLumps, pk3 } from "../src/udmf.mjs";
import { runScenarioIfMain } from "../src/template.mjs";
import { SPECIAL, THING } from "../src/doomnums.mjs";

const TECH_PILLAR = 48;
// [Doruk-Aksoy] A wall of its own on each side of the skybox, so a sky painted from the wrong way round shows another one.
export const SKY_WALLS = { north: "BRICK1", south: "COMPBLUE", east: "WOOD1", west: "SP_HOT1" };

// [Doruk-Aksoy] The yard going around behind its mirror, the wall there out past the glass by too little for the node builder to split it.
export const AROUND = [[-200, 0], [-200, 1700], [1064, 1700], [1064, 1576], [-40, 1023.95], [0, 1024], [1024, 1024], [1024, 0]];

// [Doruk-Aksoy] A sky yard with a mirror for its north wall when yardMirror, and a skybox room with one for its skyMirror wall, if any, and a pillar an actor's turn shows by; a tower no walk reaches behind the yard's south wall (yardTower) or the skybox's north one (skyTower), whose sky wall hides it; no skybox viewpoint when plain; when crossing, the yard goes around behind its mirror, its wall there crossing the glass's plane between the glass and the reflected eye.
export function buildMirrorSkyboxMap({ yardMirror = false, skyMirror = null, yardTower = false, skyTower = false, plain = false, crossing = false }) {
  const m = new UdmfMap();
  const mirror = { special: SPECIAL.Line_Mirror };
  const yard = m.sector({ heightfloor: 0, heightceiling: 256, texturefloor: "FLOOR4_8", textureceiling: "F_SKY1", lightlevel: 192 });
  const outline = crossing ? AROUND : [[0, 0], [0, 1024], [1024, 1024], [1024, 0]];
  outline.forEach(([x, y], i) => {
    const [x2, y2] = outline[(i + 1) % outline.length];
    m.wall(x, y, x2, y2, yard, { texturemiddle: "STARTAN2" }, yardMirror && y === 1024 && y2 === 1024 ? mirror : {});
  });
  m.room(4000, 0, 4512, 512, { heightfloor: 0, heightceiling: 384, texturefloor: "FLOOR0_1", textureceiling: skyTower ? "F_SKY1" : "CEIL5_1", lightlevel: 255 },
    (edge) => ({ side: { texturemiddle: SKY_WALLS[edge] }, line: edge === skyMirror ? mirror : {} }));
  const tower = { heightfloor: 0, heightceiling: 1024, texturefloor: "FLOOR0_1", textureceiling: "CEIL5_1", lightlevel: 255 };
  if (yardTower) m.room(0, -1000, 1024, -200, tower, () => ({ side: { texturemiddle: "SP_HOT1" } }));
  if (skyTower) m.room(4000, 600, 4512, 900, tower, () => ({ side: { texturemiddle: "SP_HOT1" } }));
  // [Doruk-Aksoy] Off the room's middle, so a reflection from the wrong place is off too.
  if (!plain) m.thing({ x: 4200, y: 300, height: 128, angle: 0, type: THING.SkyViewpoint });
  m.thing({ x: 4330, y: 130, angle: 90, type: TECH_PILLAR });
  m.thing({ x: 512, y: 512, angle: 90, type: 1 });
  return m;
}

// [Doruk-Aksoy] The yard's mirror showing the skybox, the skybox's own mirror, and the one in the other: the yard's shows the skybox's south side; then the hidden tower in a mirror under a skybox and under a plain sky, and in the skybox itself; and in a mirror with a wall crossing its plane.
export const CASES = {
  MAP01: { yardMirror: true }, MAP02: { skyMirror: "north" }, MAP03: { yardMirror: true, skyMirror: "south" },
  MAP04: { yardMirror: true, yardTower: true }, MAP05: { yardMirror: true, yardTower: true, plain: true }, MAP06: { skyTower: true },
  MAP07: { yardMirror: true, yardTower: true, crossing: true },
};

export function buildMirrorSkyboxWad() {
  return pk3(Object.entries(CASES).map(([map, c]) => ({ name: `maps/${map}.wad`, data: wad(mapLumps(map, buildMirrorSkyboxMap(c))) })));
}

// [Doruk-Aksoy] Near the north wall looking up, so it shows the mirror's sky low in the view and the yard's own above it.
export const VANTAGES = [
  { name: "square", at: { x: 512, y: 700, z: 0, angle: 90, pitch: -20 } },
  { name: "aslant", at: { x: 400, y: 640, z: 0, angle: 60, pitch: -15 } },
];

// [Doruk-Aksoy] The yard's sky and the wall below it, where the old engine was 4.7 to 22 off.
export const BOXES = Object.fromEntries(Object.keys(CASES).map((map) =>
  [map, Object.fromEntries(VANTAGES.map((v) => [v.name, { box: [0.02, 0.05, 0.98, 0.6], ceiling: 1, vantage: v.name }]))]));

export const SIDES = [{ name: "uz", uzdoom: true }, { name: "vk" }];

runScenarioIfMain(import.meta.url, () => ({ name: "mirrorskybox", wad: buildMirrorSkyboxWad(), maps: Object.keys(CASES),
  vantages: VANTAGES, boxes: BOXES, sides: SIDES }));
