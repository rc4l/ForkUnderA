// [Doruk-Aksoy] The level edits' showcase, one pk3 of ten maps to open and walk round in: node showcase.mjs writes it again.
import fs from "node:fs";
import path from "node:path";
import { fileURLToPath } from "node:url";
import { UdmfMap, wad, mapLumps, pk3 } from "../../../src/udmf.mjs";
import { SPECIAL, THING } from "../../../src/doomnums.mjs";
import { buildTrain } from "../train.mjs";

const here = path.dirname(fileURLToPath(import.meta.url));
const ZOMBIE = 3004, IMP = 3001, DEMON = 3002, LAUNCHER = 2003, ROCKETS = 2046, LIGHT = 9800;
const start = (m, x, y, angle) => m.thing({ x, y, angle, type: 1 });
const light = (m, x, y, z, r, g, b, radius) => m.thing({ x, y, height: z, angle: 0, type: LIGHT, arg0: r, arg1: g, arg2: b, arg3: radius });
const monster = (m, type, x, y, angle = 270) => m.thing({ x, y, angle, type, dormant: true, ambush: true });
const ring = (n, r, cx = 0, cy = 0, turn = 0) => [...Array(n)].map((_, i) => { const a = turn - i * 2 * Math.PI / n; return [Math.round(cx + r * Math.cos(a)), Math.round(cy + r * Math.sin(a))]; });
const shape = (m, points, props, outer, texture) => { const s = m.sector(props); points.forEach(([ax, ay], i) => { const [bx, by] = points[(i + 1) % points.length]; m.opening(ax, ay, bx, by, s, outer, {}, { texturebottom: texture, texturetop: texture }); }); return s; };

function raft() {
  const m = new UdmfMap();
  const pool = m.room(0, 0, 1152, 768, { heightfloor: -48, heightceiling: 256, texturefloor: "NUKAGE1", textureceiling: "CEIL5_1", lightlevel: 176 }, () => ({ side: { texturemiddle: "STONE2" } }));
  shape(m, ring(4, 136, 160, 200, Math.PI / 4), { heightfloor: 0, heightceiling: 256, texturefloor: "FLAT5_1", textureceiling: "CEIL5_1", lightlevel: 192, id: 1 }, pool, "BROWN96");
  shape(m, ring(8, 170, 800, 500), { heightfloor: 16, heightceiling: 256, texturefloor: "FLAT5_1", textureceiling: "CEIL5_1", lightlevel: 192, id: 2 }, pool, "METAL");
  monster(m, IMP, 130, 170); monster(m, ZOMBIE, 200, 230);
  for (const [x, y] of ring(5, 110, 800, 500)) monster(m, ZOMBIE, x, y);
  light(m, 800, 500, 100, 255, 160, 64, 260); light(m, 300, 200, 60, 64, 255, 64, 200);
  start(m, 576, 60, 90);
  return m;
}
function corridor() {
  const m = new UdmfMap();
  const s = m.sector({ heightfloor: 0, heightceiling: 176, texturefloor: "RROCK09", textureceiling: "RROCK09", lightlevel: 160 });
  const flesh = { texturemiddle: "SP_HOT1" };
  m.wall(0, 112, 1536, 112, s, flesh, { id: 1 }); m.wall(1536, 112, 1536, -112, s, flesh);
  m.wall(1536, -112, 0, -112, s, flesh, { id: 2 }); m.wall(0, -112, 0, 112, s, flesh);
  for (const x of [300, 700, 1100, 1450]) light(m, x, 0, 100, 255, 48, 24, 220);
  start(m, 64, 0, 0);
  return m;
}
function blast() {
  const m = new UdmfMap();
  m.room(0, 0, 1024, 768, { heightfloor: 0, heightceiling: 224, texturefloor: "FLOOR4_8", textureceiling: "CEIL3_5", lightlevel: 192 }, () => ({ side: { texturemiddle: "STARTAN2" } }));
  light(m, 512, 500, 120, 255, 200, 140, 300);
  m.thing({ x: 512, y: 160, angle: 90, type: LAUNCHER });
  for (const x of [440, 584]) m.thing({ x, y: 160, angle: 90, type: ROCKETS });
  start(m, 512, 96, 90);
  return m;
}
function arena() {
  const m = new UdmfMap();
  const s = m.sector({ heightfloor: 0, heightceiling: 256, texturefloor: "FLAT5_4", textureceiling: "F_SKY1", lightlevel: 192, id: 4 });
  const p = ring(20, 480);
  p.forEach(([ax, ay], i) => { const [bx, by] = p[(i + 1) % p.length]; m.wall(ax, ay, bx, by, s, { texturemiddle: "METAL" }); });
  for (const [x, y] of ring(12, 400)) monster(m, DEMON, x, y);
  for (const [x, y] of ring(6, 220)) monster(m, IMP, x, y);
  start(m, 0, 0, 90);
  return m;
}
function maze() {
  const m = new UdmfMap();
  const s = m.room(-520, -520, 520, 520, { heightfloor: 0, heightceiling: 160, texturefloor: "FLOOR0_1", textureceiling: "F_SKY1", lightlevel: 192 }, () => ({ side: { texturemiddle: "BRICK1" } }));
  for (let i = 0; i < 25; i++) {
    const cx = -400 + 200 * (i % 5), cy = -400 + 200 * Math.floor(i / 5), [w, h] = (i * 7) % 3 ? [94, 10] : [10, 94];
    shape(m, [[cx - w, cy - h], [cx - w, cy + h], [cx + w, cy + h], [cx + w, cy - h]], { heightfloor: 96, heightceiling: 160, texturefloor: "FLAT20", textureceiling: "F_SKY1", lightlevel: 208, id: 100 + i }, s, "BRICK1");
  }
  start(m, -500, -500, 45);
  return m;
}
function stairs() {
  const m = new UdmfMap();
  const s = m.room(-448, -384, 448, 384, { heightfloor: 0, heightceiling: 320, texturefloor: "FLOOR7_1", textureceiling: "CEIL5_1", lightlevel: 184 }, () => ({ side: { texturemiddle: "GRAY1" } }));
  shape(m, [[212, -200], [212, -20], [420, -20], [420, -200]], { heightfloor: 200, heightceiling: 320, texturefloor: "FLAT5_1", textureceiling: "CEIL5_1", lightlevel: 208 }, s, "GRAY1");
  light(m, 0, 0, 160, 120, 160, 255, 320);
  start(m, 0, -300, 90);
  return m;
}
function canal() {
  const SOLID = 1, SWIM = 2, CANAL = 10, WEST = 11, EAST = 12, WATER = -24, BED = -160, SHORE = 224, NOTCH = 352, HALF = 64, END = 512;
  const m = new UdmfMap();
  const sky = { heightceiling: 384, textureceiling: "F_SKY1" };
  const bank = { ...sky, heightfloor: 0, texturefloor: "FLAT5_7", lightlevel: 240 };
  const west = m.sector(bank), east = m.sector(bank);
  const bed = { ...sky, texturefloor: "FLAT1_1", lightlevel: 224 };
  const water = m.sector({ ...bed, heightfloor: BED, id: CANAL });
  // [Doruk-Aksoy] Stairs out of the water at the south end, the first ones under it.
  const steps = [...Array(6)].map((_, k) => { const heightfloor = -136 + 24 * k; return { y: -320 - 32 * k, s: m.sector({ ...bed, heightfloor, ...(heightfloor < WATER ? { id: CANAL } : {}) }) }; });
  const stone = { texturebottom: "STONE2" }, wall = { texturemiddle: "STONE3" };
  const outer = (ax, ay, bx, by, s) => m.wall(ax, ay, bx, by, s, wall);
  outer(-640, -END, -640, END, west); outer(-640, END, -SHORE, END, west); outer(-SHORE, -END, -640, -END, west);
  outer(640, END, 640, -END, east); outer(SHORE, END, 640, END, east); outer(640, -END, SHORE, -END, east);
  outer(-SHORE, END, SHORE, END, water); outer(SHORE, -END, -SHORE, -END, steps[5].s);
  // [Doruk-Aksoy] Each shore with its notch, the west one walked south and the east one north, so the bank is on the right.
  const shore = (points, s) => points.slice(1).forEach(([x, y], i) => m.opening(...points[i], x, y, s, water, {}, stone));
  shore([[-SHORE, END], [-SHORE, HALF], [-NOTCH, HALF], [-NOTCH, -HALF], [-SHORE, -HALF], [-SHORE, -320]], west);
  shore([[SHORE, -320], [SHORE, -HALF], [NOTCH, -HALF], [NOTCH, HALF], [SHORE, HALF], [SHORE, END]], east);
  steps.forEach(({ y, s }, k) => {
    m.opening(-SHORE, y, -SHORE, y - 32, west, s, {}, stone);
    m.opening(SHORE, y - 32, SHORE, y, east, s, {}, stone);
    // [Doruk-Aksoy] The rise shows on the deeper side, to the north.
    m.opening(-SHORE, y, SHORE, y, s, k ? steps[k - 1].s : water, {}, stone);
  });
  // [Doruk-Aksoy] The platforms: the canal's own bed and water with a slab over them, two units off everything.
  for (const [id, x0, x1] of [[WEST, -NOTCH + 2, -SHORE - 2], [EAST, SHORE + 2, NOTCH - 2]])
    m.block(x0, -HALF + 2, x1, HALF - 2, { ...bed, heightfloor: BED, id }, water);
  // [Doruk-Aksoy] Control rooms, a wall for each sector that gets the 3D floor.
  const control = (x, floor, ceiling, flat, texture, kind, alpha, tags, props = {}) => {
    const edges = ["west", "north", "east", "south"];
    m.room(x, 800, x + 64, 864, { heightfloor: floor, heightceiling: ceiling, texturefloor: flat, textureceiling: flat, lightlevel: 224, ...props }, (edge) => {
      const id = tags[edges.indexOf(edge)];
      return { side: { texturemiddle: texture }, line: id ? { special: SPECIAL.Sector_Set3DFloor, arg0: id, arg1: kind, arg2: 0, arg3: alpha } : {} };
    });
  };
  control(0, BED - 16, WATER, "FWATER1", "FWATER1", SWIM, 150, [CANAL, WEST, EAST], { lightcolor: 0x9fc4ff, fadecolor: 0x081828 });
  control(128, -16, 0, "FLOOR4_8", "METAL", SOLID, 255, [WEST, EAST]);
  // [Doruk-Aksoy] A switch post beside each notch.
  for (const side of [-1, 1]) {
    const x = side * 264, s = side < 0 ? west : east;
    const post = { special: SPECIAL.ACS_Execute, arg0: 950, playeruse: true, repeatspecial: true };
    const y0 = 96, y1 = 128;
    for (const [ax, ay, bx, by] of [[x - 16, y0, x + 16, y0], [x + 16, y0, x + 16, y1], [x + 16, y1, x - 16, y1], [x - 16, y1, x - 16, y0]])
      m.wall(ax, ay, bx, by, s, { texturemiddle: "SW1METAL" }, post);
    m.thing({ x, y: y0 - 12, height: 72, angle: 0, type: LIGHT, arg0: 255, arg1: 200, arg2: 96, arg3: 96 });
  }
  for (const [x, y] of [[0, 260], [0, -200]]) m.thing({ x, y, height: 40, angle: 0, type: LIGHT, arg0: 32, arg1: 120, arg2: 255, arg3: 260 });
  m.thing({ x: -330, y: 40, height: -BED, angle: 0, type: THING.ExplosiveBarrel, id: 60 });
  m.thing({ x: 330, y: -40, height: -BED, angle: 0, type: THING.ExplosiveBarrel, id: 61 });
  m.thing({ x: -120, y: 0, angle: 0, type: THING.ExplosiveBarrel, id: 62 });
  m.thing({ x: -440, y: 40, angle: 0, type: 1 });
  return m;
}

function chasm() {
  const EDGE = 300, END = 640, WIDE = 320, FAR = 96;
  const m = new UdmfMap();
  const sky = { heightceiling: 448, textureceiling: "F_SKY1" };
  const near = m.sector({ ...sky, heightfloor: 0, texturefloor: "FLAT5_7", lightlevel: 240 });
  const pit = m.sector({ ...sky, heightfloor: -256, texturefloor: "FLAT1_1", lightlevel: 208 });
  const far = m.sector({ ...sky, heightfloor: FAR, texturefloor: "FLAT5_7", lightlevel: 240 });
  const wall = { texturemiddle: "STONE3" }, edge = { texturebottom: "STONE2" };
  const outer = (ax, ay, bx, by, s) => m.wall(ax, ay, bx, by, s, wall);
  outer(-END, -WIDE, -END, WIDE, near); outer(-END, WIDE, -EDGE, WIDE, near); outer(-EDGE, -WIDE, -END, -WIDE, near);
  outer(-EDGE, WIDE, EDGE, WIDE, pit); outer(EDGE, -WIDE, -EDGE, -WIDE, pit);
  outer(EDGE, WIDE, END, WIDE, far); outer(END, WIDE, END, -WIDE, far); outer(END, -WIDE, EDGE, -WIDE, far);
  m.opening(-EDGE, WIDE, -EDGE, -WIDE, near, pit, {}, edge);
  m.opening(EDGE, -WIDE, EDGE, WIDE, far, pit, {}, edge);
  const post = { special: SPECIAL.ACS_Execute, arg0: 960, playeruse: true, repeatspecial: true };
  for (const [ax, ay, bx, by] of [[-376, 128, -344, 128], [-344, 128, -344, 160], [-344, 160, -376, 160], [-376, 160, -376, 128]]) m.wall(ax, ay, bx, by, near, { texturemiddle: "SW1METAL" }, post);
  m.thing({ x: -360, y: 110, height: 72, angle: 0, type: LIGHT, arg0: 255, arg1: 200, arg2: 96, arg3: 96 });
  for (const x of [-120, 120]) m.thing({ x, y: 0, height: 60, angle: 0, type: LIGHT, arg0: 64, arg1: 120, arg2: 255, arg3: 220 });
  m.thing({ x: -480, y: 0, angle: 0, type: 1 });
  return m;
}

function edge() {
  const m = new UdmfMap();
  const room = m.sector({ heightfloor: 0, heightceiling: 640, texturefloor: "FLOOR4_8", textureceiling: "F_SKY1", lightlevel: 232 });
  const wall = { texturemiddle: "STONE3" }, corners = [[-620, -620], [-620, 420], [620, 420], [620, -620]];
  corners.forEach(([x, y], i) => m.wall(x, y, ...corners[(i + 1) % 4], room, wall));
  const box = (x, y, w, h, inside, outside, texturebottom) => {
    const c = [[x - w, y - h], [x - w, y + h], [x + w, y + h], [x + w, y - h]];
    c.forEach(([ax, ay], i) => m.opening(ax, ay, ...c[(i + 1) % 4], inside, outside, {}, { texturebottom }));
  };
  [210, 0, -210].forEach((y, i) => {
    const look = { heightceiling: 640, textureceiling: "F_SKY1" };
    const platform = m.sector({ ...look, heightfloor: 16, texturefloor: "FLOOR0_3", lightlevel: 255, id: 10 + i });
    const block = m.sector({ ...look, heightfloor: 72, texturefloor: "FLAT23", lightlevel: 255, id: 20 + i });
    box(-380, y, 96, 72, platform, room, "METAL");
    // [Doruk-Aksoy] In the last lane the block stands in the platform, so it is part of what moves.
    if (i === 2) box(-340, y, 24, 40, block, platform, "SHAWN2"); else box(150, y, 40, 72, block, room, "SHAWN2");
  });
  m.thing({ x: 0, y: -560, angle: 90, type: 1 });
  return m;
}

const DECORATE = `actor ShowRocket : Rocket replaces Rocket { States { Death: MISL B 0 bright A_Explode
  MISL B 8 bright ACS_NamedExecuteAlways("Blast", 0) goto Super::Death+1 } }\n`;

const object = (file) => fs.readFileSync(path.join(here, file));
// [Doruk-Aksoy] MAP01 on, each with the scripts it runs.
export const MAPS = [[raft, "show.o"], [corridor, "show.o"], [blast, "show.o"], [arena, "show.o"], [maze, "show.o"], [stairs, "show.o"],
  [canal, "canal.o"], [chasm, "platform.o"], [edge, "intoanother.o"], [buildTrain, "../train.o"]];
export const FILE = path.join(here, "level-geometry-showcase.pk3");
const mapName = (i) => `MAP${String(i + 1).padStart(2, "0")}`;
export const buildShowcase = () => pk3([...MAPS.map(([build, scripts], i) => ({ name: `maps/${mapName(i)}.wad`, data: wad(mapLumps(mapName(i), build(), { behavior: object(scripts) })) })),
  { name: "decorate.txt", data: DECORATE }]);

if (process.argv[1] && path.resolve(process.argv[1]) === fileURLToPath(import.meta.url)) fs.writeFileSync(FILE, buildShowcase());
