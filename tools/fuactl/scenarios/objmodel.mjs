// [Doruk-Aksoy] OBJ models through MODELDEF, an octagonal prism with textured quad sides and an eight-cornered cap beside files that are broken on purpose, UZDoom against ours: exit 0 when both draw the prism alike and ours loads the broken ones without a crash, which UZDoom's side leaves out since it stops on them.
//
// usage:  node scenarios/objmodel.mjs [port]
import { UdmfMap, wad, mapLumps, pk3 } from "../src/udmf.mjs";
import { runScenarioIfMain, MUTE } from "../src/template.mjs";

// [Doruk-Aksoy] A cap's corners as one face, or with `fan` as the triangles our parse fans it into, which UZDoom (four corners a face at most) reads alike.
export const capFaces = (corners, fan) => (fan ? corners.slice(1, -1).map((c, k) => `f ${corners[0]} ${c} ${corners[k + 2]}`) : [`f ${corners.join(" ")}`]);

// [Doruk-Aksoy] An octagonal prism `radius` wide and `height` tall, Y up as OBJ has it: the bottom before any usemtl, eight quad sides in STARTAN2 and the top one eight-cornered face in BROWN1 by negative indices, with comments and CRLF.
// [Doruk-Aksoy] `uzdoomSafe` leaves out what UZDoom's loader misreads, a face before the first usemtl (it shifts every later surface a face) and caps past four corners, for pictures judged against UZDoom.
export function prismObj(radius = 32, height = 96, { uzdoomSafe = false } = {}) {
  const lines = ["# octagonal prism", "o prism"];
  const ring = (y) => { for (let i = 0; i < 8; i++) { const a = (i * Math.PI) / 4; lines.push(`v ${(radius * Math.cos(a)).toFixed(4)} ${y} ${(radius * Math.sin(a)).toFixed(4)}`); } };
  ring(0);
  ring(height);
  for (let i = 0; i < 8; i++) lines.push(`vt ${i / 8} 0`, `vt ${i / 8} 1`);
  // [Doruk-Aksoy] The cap's one coordinate is 0.4, never a texel edge at a power-of-two size, as 0.5 left each implementation to round onto either neighbour.
  lines.push("vt 1 0", "vt 1 1", "vt 0.4 0.4");
  // [Doruk-Aksoy] Every face counter-clockwise seen from outside, as OBJ fronts are, so it draws the same with back faces culled (checked against UZDoom).
  const bottom = capFaces([1, 2, 3, 4, 5, 6, 7, 8], uzdoomSafe);
  if (!uzdoomSafe) lines.push(...bottom);
  lines.push("usemtl STARTAN2");
  if (uzdoomSafe) lines.push(...bottom);
  for (let i = 0; i < 8; i++) {
    const j = (i + 1) % 8, ti = i * 2 + 1, tj = i === 7 ? 17 : (i + 1) * 2 + 1;
    lines.push(`f ${i + 1}/${ti} ${i + 9}/${ti + 1} ${j + 9}/${tj + 1} ${j + 1}/${tj}`);
  }
  lines.push("usemtl BROWN1", "s off");
  lines.push(...capFaces([-1, -2, -3, -4, -5, -6, -7, -8].map((v) => `${v}/-1`), uzdoomSafe));
  return lines.join("\r\n") + "\r\n";
}

// [Doruk-Aksoy] Files each broken a different way, none of which may crash the load or the draw.
export const BROKEN = {
  "outofrange.obj": "v 0 0 0\nv 32 0 0\nv 0 64 0\nusemtl BROWN1\nf 1 2 9\nf 1 2 3\nf 0 1 2\nf 1/7 2 3\n",
  "empty.obj": "",
  "garbage.obj": "\u0001ÿ not an obj\nf x y z\nv 1\n",
  "manymaterials.obj": "v 0 0 0\nv 16 0 0\nv 0 32 0\n" + Array.from({ length: 40 }, (_, i) => `usemtl BROWN1\nf 1 2 3\n# ${i}`).join("\n") + "\n",
};

export const ACTORS = [
  { name: "ZXObjPrism", num: 20220, file: "prism.obj" },
  ...Object.keys(BROKEN).map((file, i) => ({ name: `ZXObjBroken${i}`, num: 20221 + i, file })),
];

function decorate(actors) {
  return actors.map((a) => `Actor ${a.name} ${a.num}\n{\n  Radius 16\n  Height 64\n  +NOGRAVITY\n  +NOINTERACTION\n` +
    `  States\n  {\n  Spawn:\n    ELEC A -1\n    Stop\n  }\n}\n`).join("\n");
}

function modeldef(actors) {
  return actors.map((a) => `Model ${a.name}\n{\n  Path "models/"\n  Model 0 "${a.file}"\n  Scale 1.0 1.0 1.0\n  FrameIndex ELEC A 0 0\n}\n`).join("\n");
}

// [Doruk-Aksoy] The prism straight ahead, the broken ones in a row behind it and a pillar off to its side; MAP02 the same room with none of them.
export const PRISM_AT = { x: 512, y: 400 };
function room(withActors, actors = ACTORS) {
  const m = new UdmfMap();
  const ROOM = { heightfloor: 0, heightceiling: 256, texturefloor: "FLOOR4_8", textureceiling: "CEIL3_5", lightlevel: 192 };
  const hall = m.room(0, 0, 1024, 1024, ROOM, () => ({ side: { texturemiddle: "BROWN96" } }));
  // [Doruk-Aksoy] A pillar to look down from, since a vantage stands on the floor.
  m.block(640, 268, 704, 332, { ...ROOM, heightfloor: 160 }, hall, () => ({ texturebottom: "BROWN96" }));
  if (withActors) {
    m.thing({ ...PRISM_AT, angle: 90, type: actors[0].num });
    actors.slice(1).forEach((a, i) => m.thing({ x: 300 + i * 140, y: 800, angle: 90, type: a.num }));
  }
  m.thing({ x: 512, y: 150, angle: 90, type: 1 });
  return m;
}

// [Doruk-Aksoy] With `uzdoom`, the prism UZDoom reads as ours does and none of the broken files, for UZDoom's side.
export function buildObjModelPk3({ uzdoom = false } = {}) {
  const actors = uzdoom ? ACTORS.slice(0, 1) : ACTORS;
  return pk3([
    { name: "maps/MAP01.wad", data: wad(mapLumps("MAP01", room(true, actors))) },
    { name: "maps/MAP02.wad", data: wad(mapLumps("MAP02", room(false))) },
    { name: "decorate.txt", data: decorate(actors) },
    { name: "modeldef.txt", data: modeldef(actors) },
    { name: "models/prism.obj", data: prismObj(32, 96, { uzdoomSafe: uzdoom }) },
    ...Object.entries(uzdoom ? {} : BROKEN).map(([file, text]) => ({ name: `models/${file}`, data: Buffer.from(text, "latin1") })),
  ]);
}

// [Doruk-Aksoy] From the south at eye height at the prism's sides, and from the pillar down onto its eight-cornered cap.
export const VANTAGES = [
  { name: "ahead", at: { x: 512, y: 150, z: 0, angle: 90, pitch: 10 } },
  { name: "above", at: { x: 672, y: 300, z: 160, angle: 148, pitch: 40 } },
];

// [Doruk-Aksoy] The prism, 0.45-0.55 across and 0.20-0.51 down at eye height, and 0.45-0.55 across and 0.36-0.61 down from the pillar.
const BOX = { ahead: [0.44, 0.19, 0.56, 0.52], above: [0.44, 0.35, 0.56, 0.62] };
// [Doruk-Aksoy] Each view's prism UZDoom against ours, and ours against the empty room so it is there at all.
export const BOXES = { MAP01: Object.fromEntries(Object.entries(BOX).flatMap(([vantage, box]) => [
  [`${vantage}Prism`, { box, vantage, pair: ["uz", "vk"], ceiling: 1 }],
  [`${vantage}Drawn`, { box, vantage, pair: ["vk", "vkEmpty"], floor: 10 }],
])) };

export const SIDES = [{ name: "uz", uzdoom: true, wad: buildObjModelPk3({ uzdoom: true }) }, { name: "vk", launchCvars: MUTE }, { name: "vkEmpty", launchCvars: MUTE, commands: ["map MAP02"] }];

runScenarioIfMain(import.meta.url, () => ({ name: "objmodel", wad: buildObjModelPk3(), maps: ["MAP01"],
  vantages: VANTAGES, boxes: BOXES, sides: SIDES }));
