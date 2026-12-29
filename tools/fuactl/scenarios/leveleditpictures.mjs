// [Doruk-Aksoy] A map a script changed (features/level-edit) pictured beside one built in that shape: exit 0 when a wall split and pushed in, another moved, a pit moved, one turned and a raised sector that was added draw as if the map came that way, point lights' glow included, and so do a 3D floor slab moved over 3D floor water with the barrel it carries and one made of nothing over the same water, and the pictures and slopes of floors that moved or turned with all inside them, while the ground and ceiling that only go on round them stay.
//
// usage:  node scenarios/leveleditpictures.mjs [port]
import { UdmfMap, wad, mapLumps, pk3, float } from "../src/udmf.mjs";
import { runScenarioIfMain } from "../src/template.mjs";
import { library } from "./leveledit.mjs";
import { SPECIAL, THING } from "../src/doomnums.mjs";

const ROOM = { heightfloor: 0, heightceiling: 256, texturefloor: "FLAT5_1", textureceiling: "CEIL3_5", lightlevel: 176 };
const TOP = "FLAT5_1";
const side = { texturemiddle: "STARTAN2" };
const trim = () => ({ texturebottom: "STARTAN2" });
const POINT_LIGHT = 9800;
const SOLID = 1, SWIMMABLE = 2, POOL_TAG = 5, FERRY_TAG = 6, MADE_TAG = 14;
// [Doruk-Aksoy] Corner i of the regular hexagon fua_AddSector makes, rounded as it does.
const hexagon = (x, y, radius) => (i) => [x + radius * Math.cos(i * Math.PI / 3), y + radius * Math.sin(i * Math.PI / 3)].map((v) => Math.floor(v * 65536 + 0.5) / 65536);

// [Doruk-Aksoy] A pool of 3D floor water with a ledge to look from, and a sector in it that has a slab over the same water.
function pool(m, [dx, dy], built) {
  const bed = { heightfloor: -96, heightceiling: 192, texturefloor: "FLAT1_1", textureceiling: "CEIL3_5", lightlevel: 192 };
  const water = m.sector({ ...bed, id: POOL_TAG }), ledge = m.sector({ ...bed, heightfloor: 0, texturefloor: "FLOOR4_8" });
  const wall = { texturemiddle: "STONE2" };
  m.wall(1264, 0, 1200, 0, ledge, wall); m.wall(1200, 0, 1200, 512, ledge, wall); m.wall(1200, 512, 1264, 512, ledge, wall);
  m.wall(1264, 512, 1712, 512, water, wall); m.wall(1712, 512, 1712, 0, water, wall); m.wall(1712, 0, 1264, 0, water, wall);
  m.opening(1264, 512, 1264, 0, ledge, water, {}, { texturebottom: "STONE2" });
  m.block(1360 + dx, 192 + dy, 1488 + dx, 320 + dy, { ...bed, id: FERRY_TAG }, water);
  m.thing({ x: 1400 + dx, y: 240 + dy, height: 96, angle: 0, type: THING.ExplosiveBarrel });
  const control = (y, floor, ceiling, flat, texture, kind, alpha, tags, props = {}) => m.room(1800, y, 1864, y + 64, { heightfloor: floor, heightceiling: ceiling, texturefloor: flat, textureceiling: flat, lightlevel: 192, ...props },
    (edge) => ({ side: { texturemiddle: texture }, line: tags[edge] ? { special: SPECIAL.Sector_Set3DFloor, arg0: tags[edge], arg1: kind, arg3: alpha } : {} }));
  if (built) {
    const slab = m.sector({ ...bed, id: MADE_TAG }), corner = hexagon(1600, 420, 48);
    for (let i = 0; i < 6; i++) m.opening(...corner(i), ...corner((i + 1) % 6), water, slab, {}, {});
    control(256, 16, 32, "FLAT20", "METAL", SOLID, 255, { west: MADE_TAG });
  }
  control(0, -112, -24, "FLAT14", "FLAT14", SWIMMABLE, 150, { west: POOL_TAG, east: FERRY_TAG, ...(built ? { north: MADE_TAG } : {}) });
  control(128, -16, 0, TOP, "METAL", SOLID, 255, { west: FERRY_TAG }, built ? panned({ x: -dx, y: dy, angle: 0 }) : {});
}

const fixed = (v) => Math.floor(v * 65536 + 0.5) / 65536;
const panned = ({ x, y, angle }) => ({ xpanningfloor: x, ypanningfloor: y, rotationfloor: angle, xpanningceiling: x, ypanningceiling: y, rotationceiling: angle });

// [Doruk-Aksoy] A turn round a centre and a move after it: where a point, a flat's picture and a slope of the map go.
function motion(cx, cy, turn, dx, dy) {
  const c = Math.cos(turn * 2 * Math.PI), s = Math.sin(turn * 2 * Math.PI);
  const point = ([x, y]) => [cx + (x - cx) * c - (y - cy) * s + dx, cy + (x - cx) * s + (y - cy) * c + dy];
  const [ox, oy] = point([0, 0]);
  return { point: (p) => point(p).map(fixed), place: { x: fixed(-(ox * c + oy * s)), y: fixed(-(ox * s - oy * c)), angle: -turn * 360 },
    slope: ([a, b, k, d]) => { const na = a * c - b * s, nb = a * s + b * c; return [na, nb, k, d - na * ox - nb * oy]; } };
}
const STAY = motion(0, 0, 0, 0, 0);

// [Doruk-Aksoy] What moves with all that goes with it: a turned slab, a slope, sectors in sectors, and a slab that was moved and put back.
function followers(m, built) {
  // [Doruk-Aksoy] The hall's own ceiling goes on over all of them, and so does its floor under the slabs, so those stay.
  const floorOf = ({ place }) => ({ xpanningfloor: place.x, ypanningfloor: place.y, rotationfloor: place.angle });
  const hall = m.room(0, -1200, 1024, -200, ROOM, () => ({ side }));
  const planks = { ...ROOM, texturefloor: TOP };
  const square = (cx, cy, half, props, outer, go, edge = {}) => {
    const corners = [[-1, -1], [-1, 1], [1, 1], [1, -1]].map(([x, y]) => go.point([cx + x * half, cy + y * half]));
    const s = m.sector(props);
    corners.forEach((at, i) => m.opening(...at, ...corners[(i + 1) % 4], s, outer, {}, edge));
    return s;
  };
  const slab = (y, id, go) => m.room(1800, y, 1864, y + 64, { ...planks, textureceiling: TOP, heightfloor: 8, heightceiling: 24, ...panned(go.place) },
    (edge) => ({ side: { texturemiddle: "METAL" }, line: edge === "west" ? { special: SPECIAL.Sector_Set3DFloor, arg0: id, arg1: SOLID, arg3: 255 } : {} }));
  const pick = (...go) => (built ? motion(...go) : STAY);
  const turned = pick(192, -640, 0.125, 24, -16);
  square(192, -640, 64, { ...planks, id: 30 }, hall, turned);
  slab(-600, 30, turned);
  const tilt = pick(448, -640, 0.125, -16, 24), long = Math.hypot(0.25, 1);
  const [a, b, c, d] = tilt.slope([-0.25 / long, 0, 1 / long, (0.25 * 448 - 32) / long]);
  square(448, -640, 64, { ...planks, id: 31, ...floorOf(tilt), floorplane_a: float(a), floorplane_b: float(b), floorplane_c: float(c), floorplane_d: float(d) }, hall, tilt, trim());
  const nest = pick(704, -640, 0.125, 16, 16);
  let round = hall;
  [[80, 8, 32], [48, 16, 0], [20, 24, 0]].forEach(([half, heightfloor, id]) => { round = square(704, -640, half, { ...planks, heightfloor, id, ...floorOf(nest) }, round, nest, trim()); });
  square(896, -640, 48, { ...planks, id: 33 }, hall, STAY);
  slab(-500, 33, STAY);
}

// [Doruk-Aksoy] A sector added where the first line east has no picture, so that its walls look like the nearest one that has, and a yard with no pictures on any wall, where a pit is filled over, so nothing is built for it.
function bareBeside(m, built) {
  const court = m.sector(ROOM), nook = m.sector(ROOM);
  m.wall(512, -2400, 0, -2400, court, side); m.wall(0, -2400, 0, -1888, court, side); m.wall(0, -1888, 512, -1888, court, side);
  m.wall(512, -1888, 704, -1888, nook, side); m.wall(704, -1888, 704, -2400, nook, side); m.wall(704, -2400, 512, -2400, nook, side);
  m.opening(512, -1888, 512, -2400, court, nook, {}, {});
  m.room(800, -2400, 1312, -1888, ROOM, () => ({ side: {} }));
  if (!built) return;
  const s = m.sector({ ...ROOM, heightfloor: 40, id: 16 }), corner = hexagon(256, -2144, 48), look = { texturebottom: "STARTAN2", texturetop: "STARTAN2" };
  for (let i = 0; i < 6; i++) m.opening(...corner(i), ...corner((i + 1) % 6), court, s, look, look);
}

export function buildMap(built) {
  const m = new UdmfMap();
  const hall = m.sector(ROOM);
  const north = built ? 960 : 1024;
  if (built) {
    m.wall(0, 0, 96, 512, hall, side);
    m.wall(96, 512, 0, north, hall, { ...side, offsetx: 352 });
  } else m.wall(0, 0, 0, north, hall, side, { id: 20 });
  m.wall(0, north, 1024, north, hall, side, { id: 22 });
  m.wall(1024, north, 1024, 0, hall, side);
  m.wall(1024, 0, 0, 0, hall, side);
  const [dx, dy] = built ? [24, 40] : [0, 0];
  m.block(256 + dx, 256 + dy, 384 + dx, 384 + dy, { ...ROOM, texturefloor: TOP, heightfloor: -32, id: 3, ...(built ? { xpanningfloor: -24, ypanningfloor: 40 } : {}) }, hall, trim, trim);
  m.block(576, 256, 704, 384, { ...ROOM, texturefloor: TOP, heightfloor: -32, id: 4, ...(built ? { rotationfloor: -90 } : {}) }, hall, trim, trim);
  if (built) {
    const s = m.sector({ ...ROOM, heightfloor: 48, id: 9 });
    const corner = hexagon(704, 704, 64);
    for (let i = 0; i < 6; i++) m.opening(...corner(i), ...corner((i + 1) % 6), hall, s, { texturebottom: "STARTAN2", texturetop: "STARTAN2" }, { texturebottom: "STARTAN2", texturetop: "STARTAN2" });
  }
  bareBeside(m, built);
  pool(m, built ? [48, 32] : [0, 0], built);
  followers(m, built);
  m.thing({ x: 200, y: 512, height: 48, angle: 0, type: POINT_LIGHT, arg0: 255, arg1: 64, arg2: 32, arg3: 180 });
  m.thing({ x: 640, y: 600, height: 80, angle: 0, type: POINT_LIGHT, arg0: 32, arg1: 96, arg2: 255, arg3: 160 });
  // [Doruk-Aksoy] Over the pool, its reach taking in the ledge's higher floor and the slab made of nothing, neither of which is its own to stand between.
  m.thing({ x: 1440, y: 400, height: 84, angle: 0, type: POINT_LIGHT, arg0: 200, arg1: 200, arg2: 160, arg3: 120 });
  m.thing({ x: 512, y: 128, angle: 90, type: 1 });
  return m;
}

export const buildPk3 = (built) => pk3([{ name: "maps/MAP01.wad", data: wad(mapLumps("MAP01", buildMap(built))) }, ...library()]);

const vantage = (name, x, y, z, angle, pitch) => ({ name, at: { x, y, z, angle, pitch } });
// [Doruk-Aksoy] The ferry first, so that its slab is seen before its last move: a sector first seen counts as changed.
const VANTAGES = [vantage("ferry", 1230, 200, 0, 15, 15), vantage("west", 480, 512, 0, 180, 5), vantage("moved", 340, 200, 0, 90, 30), vantage("turned", 640, 210, 0, 90, 30), vantage("added", 480, 560, 0, 35, 5), vantage("over", 960, 60, 0, 135, 5), vantage("made", 1230, 330, 0, 14, 5),
  vantage("slab", 192, -810, 0, 90, 20), vantage("slope", 448, -840, 0, 90, 20), vantage("nested", 704, -840, 0, 90, 20), vantage("home", 896, -800, 0, 90, 20), vantage("bare", 256, -2340, 0, 90, 10), vantage("filled", 1056, -2340, 0, 90, 40)];

runScenarioIfMain(import.meta.url, () => ({ name: "leveleditpictures", wad: buildPk3(true), maps: ["MAP01"], vantages: VANTAGES, pinTics: true,
  // [Doruk-Aksoy] Below the console's lines, which name each side's own file.
  boxes: { MAP01: { frame: { box: [0, 0.06, 1, 1], ceiling: 0.05 } } },
  sides: [{ name: "built", wad: buildPk3(true) }, { name: "edited", wad: buildPk3(false), commands: ["puke 930"] }] }));
