// [Doruk-Aksoy] An OBJ and an MD3 of 40 surfaces, each a panel in a colour of its own, UZDoom against ours: exit 0 when the eight past MD3_MAX_SURFACES (32), the board's top row, are drawn as the rest are, which arluminae's 36-material tower lost.
//
// usage:  node scenarios/manysurfaces.mjs [port]
import { UdmfMap, wad, mapLumps, pk3 } from "../src/udmf.mjs";
import { runScenarioIfMain, MUTE } from "../src/template.mjs";
import { encodePNG } from "../src/pngcore.mjs";
import { md3 } from "../src/quakemodel.mjs";

export const COLUMNS = 8, ROWS = 5, PANEL = 24;

// [Doruk-Aksoy] Panel `i`'s skin and colour, no two alike and all far from the brown wall behind.
export const skinName = (i) => `zxp${String(i).padStart(2, "0")}.png`;
export const colourOf = (i) => [i % 2 ? 230 : 30, 40 + (i % COLUMNS) * 28, 80 + Math.floor(i / COLUMNS) * 40];

// [Doruk-Aksoy] Panel `i`'s corners as seen from the front, [across to the right, up], counter-clockwise from the lower left; rows go up, so the last eight are the top one.
function panel(i) {
  const left = (i % COLUMNS - COLUMNS / 2) * PANEL, low = Math.floor(i / COLUMNS) * PANEL;
  return [[left, low], [left + PANEL, low], [left + PANEL, low + PANEL], [left, low + PANEL]];
}
const PANELS = Array.from({ length: COLUMNS * ROWS }, (_, i) => i);
const UV = [[0, 1], [1, 1], [1, 0], [0, 0]];

// [Doruk-Aksoy] The board facing +X, whose right seen from there is -Z in OBJ (Y up) and +Y in MD3 (Z up).
export function boardObj() {
  const lines = ["# board", ...UV.map(([u, v]) => `vt ${u} ${1 - v}`)];
  for (const i of PANELS) lines.push(...panel(i).map(([x, y]) => `v 0 ${y} ${-x}`));
  for (const i of PANELS) lines.push(`usemtl ${skinName(i)}`, `f ${UV.map((_, c) => `${i * 4 + c + 1}/${c + 1}`).join(" ")}`);
  return lines.join("\n") + "\n";
}
export const boardMd3 = () => md3({ surfaces: PANELS.map((i) => ({
  frames: [panel(i).map(([x, y]) => [0, x, y])], uvs: UV, tris: [[0, 2, 1], [0, 3, 2]], shader: skinName(i) })) });

export const ACTORS = [{ name: "ZXBoardObj", num: 20240, file: "board.obj", x: 300 }, { name: "ZXBoardMd3", num: 20241, file: "board.md3", x: 724 }];
const decorate = ACTORS.map((a) => `Actor ${a.name} ${a.num}\n{\n  Radius 16\n  Height 64\n  +NOGRAVITY\n  +NOINTERACTION\n  States\n  {\n  Spawn:\n    ELEC A -1\n    Stop\n  }\n}\n`).join("\n");
const modeldef = ACTORS.map((a) => `Model ${a.name}\n{\n  Path "models/"\n  Model 0 "${a.file}"\n  Scale 1.0 1.0 1.0\n  FrameIndex ELEC A 0 0\n}\n`).join("\n");

// [Doruk-Aksoy] Both boards facing south at a player who looks north at each in turn; MAP02 the same room with neither.
function room(withBoards) {
  const m = new UdmfMap();
  m.room(0, 0, 1024, 1024, { heightfloor: 0, heightceiling: 256, texturefloor: "FLOOR4_8", textureceiling: "CEIL3_5", lightlevel: 224 },
    () => ({ side: { texturemiddle: "BROWN96" } }));
  if (withBoards) for (const a of ACTORS) m.thing({ x: a.x, y: 500, angle: 270, type: a.num });
  m.thing({ x: 512, y: 100, angle: 90, type: 1 });
  return m;
}

export function buildManySurfacesPk3() {
  return pk3([
    { name: "maps/MAP01.wad", data: wad(mapLumps("MAP01", room(true))) },
    { name: "maps/MAP02.wad", data: wad(mapLumps("MAP02", room(false))) },
    { name: "decorate.txt", data: decorate },
    { name: "modeldef.txt", data: modeldef },
    { name: "models/board.obj", data: boardObj() },
    { name: "models/board.md3", data: boardMd3() },
    ...PANELS.map((i) => ({ name: `models/${skinName(i)}`, data: encodePNG(16, 16, Buffer.from(Array(256).fill(colourOf(i)).flat())) })),
  ]);
}

export const VANTAGES = [
  { name: "obj", at: { x: 300, y: 280, z: 0, angle: 90, pitch: 0 } },
  { name: "md3", at: { x: 724, y: 280, z: 0, angle: 90, pitch: 0 } },
];

// [Doruk-Aksoy] The top row, 0.337-0.663 across and 0.286-0.358 down in both views, and the four below it to 0.649.
const PAST = [0.33, 0.28, 0.67, 0.355], FIRST = [0.33, 0.362, 0.67, 0.655];
// [Doruk-Aksoy] Each board's surfaces past the 32nd and its first 32 against UZDoom's, and the past ones against the empty room so they are there at all.
export const BOXES = { MAP01: Object.fromEntries(VANTAGES.flatMap(({ name: vantage }) => [
  [`${vantage}Past32`, { box: PAST, vantage, pair: ["uz", "vk"], ceiling: 1 }],
  [`${vantage}First32`, { box: FIRST, vantage, pair: ["uz", "vk"], ceiling: 1 }],
  [`${vantage}Drawn`, { box: PAST, vantage, pair: ["vk", "vkEmpty"], floor: 10 }],
])) };

export const SIDES = [{ name: "uz", uzdoom: true }, { name: "vk", launchCvars: MUTE }, { name: "vkEmpty", launchCvars: MUTE, commands: ["map MAP02"] }];

runScenarioIfMain(import.meta.url, () => ({ name: "manysurfaces", wad: buildManySurfacesPk3(), maps: ["MAP01"],
  vantages: VANTAGES, boxes: BOXES, sides: SIDES }));
