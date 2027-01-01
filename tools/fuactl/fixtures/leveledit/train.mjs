// [Doruk-Aksoy] The train's map for scenarios/leveledittrain.mjs: a tunnel round a loop of map spots with three stations, and three cars built of sectors and 3D floors.
import fs from "node:fs";
import path from "node:path";
import { fileURLToPath } from "node:url";
import { UdmfMap, wad, mapLumps, pk3 } from "../../src/udmf.mjs";
import { SPECIAL, THING } from "../../src/doomnums.mjs";

const here = path.dirname(fileURLToPath(import.meta.url));
const MAP_SPOT = 9001, POINT_LIGHT = 9800, SOLID = 1;
export const CAR = { half: 128, space: 286, tag: 210, door: 300, doorway: 220, spots: 100 };
export const TRACK = -32, ROOF = 112;
const TUNNEL = 176, WIDE = 104, EDGE = 64, CORNER = 640;

// [Doruk-Aksoy] The route: each corner, and on the straights between them the stops, with the seconds the train waits there.
export const ROUTE = [
  [1536, 0, 4], [3400, 0, 0], [3400, 1300, 4], [3400, 2600, 0], [2300, 2600, 0], [1700, 2200, 0], [1074, 2200, 4], [0, 2200, 0], [0, 0, 0],
];

// [Doruk-Aksoy] The route's outline `off` to its right, its corners rounded, and how far along it each point is.
function besideRoute(off, step = Math.PI / 20) {
  const out = [], n = ROUTE.length;
  for (let i = 0; i < n; i++) {
    const [px, py] = ROUTE[(i + n - 1) % n], [x, y] = ROUTE[i], [qx, qy] = ROUTE[(i + 1) % n];
    const a = Math.atan2(y - py, x - px), b = Math.atan2(qy - y, qx - x);
    const turn = Math.atan2(Math.sin(b - a), Math.cos(b - a));
    if (Math.abs(turn) < 1e-9) continue;
    const cut = Math.min(CORNER * Math.tan(Math.abs(turn) / 2), Math.hypot(x - px, y - py) / 2, Math.hypot(qx - x, qy - y) / 2);
    const radius = cut / Math.tan(Math.abs(turn) / 2) * Math.sign(turn);
    const cx = x - Math.cos(a) * cut - Math.sin(a) * radius, cy = y - Math.sin(a) * cut + Math.cos(a) * radius;
    const steps = Math.max(2, Math.round(Math.abs(turn) / step));
    for (let k = 0; k <= steps; k++) {
      const at = a + turn * k / steps, r = radius + off;
      out.push([Math.round(cx + Math.sin(at) * r), Math.round(cy - Math.cos(at) * r)]);
    }
  }
  return out;
}

// [Doruk-Aksoy] A car's cells in its own directions, forward along x and its doors on the right: each a kind of sector and its corners.
function carCells(first, last) {
  const cells = [], add = (kind, ...corners) => cells.push({ kind, corners });
  const box = (kind, x0, y0, x1, y1) => add(kind, [x0, y0], [x0, y1], [x1, y1], [x1, y0]);
  const strip = (y0, y1, x, parts) => parts.forEach(([kind, wide]) => { box(kind, x, y0, x + wide, y1); x += wide; });
  strip(48, 56, -88, [["wall", 8], ["window", 48], ["wall", 8], ["window", 48], ["wall", 8], ["window", 48], ["wall", 8]]);
  strip(-56, -48, -88, [["wall", 8], ["window", 40], ["wall", 8], ["leafA", 2], ["doorway", 60], ["leafB", 2], ["wall", 8], ["window", 40], ["wall", 8]]);
  for (const x of [-88, 80]) {
    let y = -48;
    for (const [kind, high] of [["wall", 8], ["window", 12], ["wall", 8], ["frame", 40], ["wall", 8], ["window", 12], ["wall", 8]]) { box(kind, x, y, x + 8, y + high); y += high; }
  }
  // [Doruk-Aksoy] A balcony at each end behind railings, open in the middle to the next car.
  const at = (sx, sy, list) => list.map(([x, y]) => [x * sx, y * sy]);
  for (const sx of [-1, 1]) {
    for (const sy of [-1, 1]) {
      const slant = Math.hypot(16, 24), [ux, uy] = [4 * 16 / slant, 4 * 24 / slant], inward = 4 * slant / 24;
      const ix = 112 + 4 * 16 / 24 - inward, iy = 56 - (124 + inward - 112) * 24 / 16;
      add("rail", ...at(sx, sy, [[88, 56], [106, 56], [106, 52], [88, 52]]));
      add("post", ...at(sx, sy, [[106, 56], [112, 56], [112 + ux, 56 - uy], [ix + ux, 52 - uy], [ix, 52], [106, 52]]));
      add("rail", ...at(sx, sy, [[112 + ux, 56 - uy], [128 - ux, 32 + uy], [124 - ux, iy + uy], [ix + ux, 52 - uy]]));
      add("post", ...at(sx, sy, [[128 - ux, 32 + uy], [128, 32], [128, 22], [124, 22], [124, iy], [124 - ux, iy + uy]]));
    }
  }
  if (first) box("rail", 124, -22, 128, 22);
  if (last) box("rail", -128, -22, -124, 22);
  box("bench", -72, 34, 72, 48);
  box("bench", -78, -48, -42, -36);
  box("bench", 42, -48, 78, -36);
  for (const x of [-24, 24]) box("pole", x - 1.5, -21.5, x + 1.5, -18.5);
  box("bar", -68, 20, 68, 22);
  box("lamps", -64, -16, 64, 16);
  return cells;
}

const INSIDE = [[-112, -56], [-128, -32], [-128, 32], [-112, 56], [112, 56], [128, 32], [128, -32], [112, -56]];
const AROUND = [[-113, -59], [-131, -33], [-131, 33], [-113, 59], [113, 59], [131, 33], [131, -33], [113, -59]];

// [Doruk-Aksoy] The tunnel's ceiling keeps the tunnel's own light over a car, or a bright patch would glide along it.
const DARK = 120;
const LOOK = { texturefloor: "FLAT20", textureceiling: "CEIL5_1", heightceiling: TUNNEL, lightlevel: 208, lightceiling: DARK, lightceilingabsolute: true };
const KINDS = {
  sill: { heightfloor: 0, texturefloor: "FLAT20", skin: "METAL", roof: "roof" },
  floor: { heightfloor: 0, texturefloor: "FLOOR0_3", roof: "roof" },
  wall: { heightfloor: ROOF, texturefloor: "FLAT23", skin: "SHAWN2" },
  window: { heightfloor: 40, texturefloor: "FLAT23", skin: "SHAWN2", roof: "head" },
  leafA: { heightfloor: 88, texturefloor: "FLAT23", skin: "DOORSTOP", roof: "head" },
  leafB: { heightfloor: 88, texturefloor: "FLAT23", skin: "DOORSTOP", roof: "head" },
  doorway: { heightfloor: 0, texturefloor: "FLAT20", roof: "head" },
  frame: { heightfloor: 0, texturefloor: "FLAT20", roof: "head" },
  rail: { heightfloor: 0, texturefloor: "FLAT20", roof: "roof", bars: "rail" },
  post: { heightfloor: 44, texturefloor: "FLAT23", skin: "METAL", roof: "roof" },
  bench: { heightfloor: 16, texturefloor: "FLAT5_3", skin: "BROWN96", roof: "roof" },
  pole: { heightfloor: 104, texturefloor: "FLAT23", skin: "SHAWN2", roof: "roof" },
  bar: { heightfloor: 0, texturefloor: "FLOOR0_3", roof: "roof", bars: "bar" },
  lamps: { heightfloor: 0, texturefloor: "FLOOR0_3" },
};
// [Doruk-Aksoy] What each 3D floor is: its bottom, top, flats and sides, and the tag of all it is shown in.
const FLOORS = {
  roof: { tag: 230, floor: 104, ceiling: ROOF, texturefloor: "FLAT19", textureceiling: "FLAT23", side: "SHAWN2" },
  head: { tag: 231, floor: 88, ceiling: ROOF, texturefloor: "FLAT23", textureceiling: "FLAT23", side: "SHAWN2" },
  rail: { tag: 233, floor: 38, ceiling: 44, texturefloor: "FLAT23", textureceiling: "FLAT23", side: "METAL" },
  bar: { tag: 234, floor: 84, ceiling: 86, texturefloor: "FLAT23", textureceiling: "FLAT23", side: "SHAWN2" },
};

// [Doruk-Aksoy] Two pairs of tubes along the middle of each car, on a control sector of its own that has their picture lie true to that car.
const lampsOf = (car, x, y) => ({ tag: 240 + car, floor: 100, ceiling: 120, texturefloor: "FLAT17", textureceiling: "FLAT19", side: "METAL", xpanningfloor: -(x % 64), ypanningfloor: y % 64 + 32 });

const cross = ([ax, ay], [bx, by], [px, py]) => (bx - ax) * (py - ay) - (by - ay) * (px - ax);
const on = (a, b, p) => Math.abs(cross(a, b, p)) / Math.hypot(b[0] - a[0], b[1] - a[1]) < 0.01 && (p[0] - a[0]) * (p[0] - b[0]) + (p[1] - a[1]) * (p[1] - b[1]) < -1e-6;

// [Doruk-Aksoy] One car at a place: its cells become sectors joined by two-sided lines, split wherever a neighbour's corner lies on them, with the floor round them and a sill round all that carries the car's tag.
function addCar(m, tunnel, index, count, [cx, cy, angle]) {
  const cells = carCells(index === 0, index === count - 1);
  const [c, s] = [Math.cos(angle), Math.sin(angle)];
  const fixed = (v) => Math.round(v * 65536) / 65536;
  const place = ([x, y]) => [fixed(cx + x * c - y * s), fixed(cy + x * s + y * c)];
  const sectors = new Map();
  const sectorOf = (kind) => {
    if (!sectors.has(kind)) {
      const { skin, roof, bars, ...look } = KINDS[kind];
      const id = kind === "sill" ? CAR.tag + index : kind === "doorway" ? CAR.doorway + index : kind === "lamps" ? lampsOf(index, cx, cy).tag : FLOORS[bars ?? roof]?.tag;
      sectors.set(kind, m.sector({ ...LOOK, ...look, ...(id ? { id } : {}) }));
    }
    return sectors.get(kind);
  };
  const points = [...cells.flatMap((cell) => cell.corners), ...INSIDE];
  const key = (p) => p.map((v) => Math.round(v * 100)).join(",");
  // [Doruk-Aksoy] Every edge of a cell, clockwise, in parts between the corners that lie on it.
  const edges = new Map();
  const walk = (kind, corners) => {
    const area = corners.reduce((sum, p, i) => sum + cross([0, 0], p, corners[(i + 1) % corners.length]), 0);
    const round = area > 0 ? [...corners].reverse() : corners;
    round.forEach((a, i) => {
      const b = round[(i + 1) % round.length];
      const stops = [...new Map(points.filter((p) => on(a, b, p)).map((p) => [key(p), p])).values()].sort((p, q) => Math.hypot(p[0] - a[0], p[1] - a[1]) - Math.hypot(q[0] - a[0], q[1] - a[1]));
      [a, ...stops].forEach((from, k, list) => edges.set(`${key(from)}>${key(list[k + 1] ?? b)}`, { kind, from, to: list[k + 1] ?? b }));
    });
  };
  cells.forEach((cell) => walk(cell.kind, cell.corners));
  const rim = (p) => INSIDE.some((a, i) => { const b = INSIDE[(i + 1) % 8]; return key(a) === key(p) || on(a, b, p); });
  const onRim = (a, b) => INSIDE.some((p, i) => { const q = INSIDE[(i + 1) % 8]; return Math.abs(cross(p, q, a)) + Math.abs(cross(p, q, b)) < 2 && rim(a) && rim(b); });
  // [Doruk-Aksoy] The floor's own part of the outline, where no cell stands.
  const cellEdges = new Map(edges);
  walk("floor", INSIDE);
  for (const [k] of [...edges]) if (cellEdges.has(k)) edges.set(k, cellEdges.get(k));
  const join = (from, to, front, back) => {
    const a = place(from), b = place(to), [f, r] = [KINDS[front] ?? { heightfloor: TRACK }, KINDS[back] ?? { heightfloor: TRACK }];
    // [Doruk-Aksoy] Whichever floor is higher shows its skin on the lower one's side.
    const skin = (low, high) => (low.heightfloor < high.heightfloor && high.skin ? { texturebottom: high.skin } : {});
    const glass = [front, back].includes("window") && [front, back].includes("sill");
    const pane = glass ? { texturemiddle: "COMPBLUE", scaley_mid: 128 / 48 } : {};
    const leaf = [front, back].includes("doorway") && (front.startsWith("leaf") ? front : back.startsWith("leaf") ? back : null);
    m.opening(...a, ...b, sectorOf(front), back === "tunnel" ? tunnel : sectorOf(back), { ...skin(f, r), ...pane }, { ...skin(r, f), ...pane },
      { dontpegbottom: true, ...(glass ? { alpha: 0.35, renderstyle: "translucent" } : {}), ...(leaf ? { id: CAR.door + index * 2 + (leaf === "leafB" ? 1 : 0) } : {}) });
  };
  for (const [k, { kind, from, to }] of edges) {
    const back = edges.get(k.split(">").reverse().join(">"));
    if (back) { if (k < k.split(">").reverse().join(">")) join(from, to, kind, back.kind); } else join(from, to, kind, onRim(from, to) ? "sill" : "floor");
  }
  AROUND.forEach((p, i) => join(p, AROUND[(i + 1) % 8], "sill", "tunnel"));
  return { place, sectors: sectors.size };
}

// [Doruk-Aksoy] The stations: which stop, how long the platform is and how it looks.
const STATIONS = [{ stop: 0, sign: "COMPBLUE", floor: "FLOOR5_4", light: [255, 220, 160] }, { stop: 2, sign: "SW1BLUE", floor: "FLOOR4_8", light: [150, 200, 255] }, { stop: 6, sign: "BIGBRIK1", floor: "FLAT5_7", light: [255, 170, 120] }];
const LONG = 350, DEEP = 380;

export function buildTrain({ passengers = true } = {}) {
  const m = new UdmfMap();
  const tunnel = m.sector({ heightfloor: TRACK, heightceiling: TUNNEL, texturefloor: "FLAT1_3", textureceiling: "CEIL5_1", lightlevel: DARK });
  const stone = { texturemiddle: "STONE2" };
  // [Doruk-Aksoy] The inner wall, walked so the tunnel is on its right; the route runs counterclockwise.
  const inner = besideRoute(-WIDE), outer = besideRoute(WIDE);
  inner.forEach((p, i) => m.wall(...p, ...inner[(i + 1) % inner.length], tunnel, stone));
  // [Doruk-Aksoy] The outer one, broken at each station.
  const n = ROUTE.length;
  const stations = STATIONS.map((st) => {
    const [x, y] = ROUTE[st.stop], [px, py] = ROUTE[(st.stop + n - 1) % n], d = Math.hypot(x - px, y - py), way = [(x - px) / d, (y - py) / d];
    return { ...st, at: (along, off) => [Math.round(x + way[0] * along + way[1] * off), Math.round(y + way[1] * along - way[0] * off)], angle: Math.atan2(way[1], way[0]) };
  });
  outer.forEach((a, i) => {
    const b = outer[(i + 1) % outer.length];
    const hit = stations.find((st) => on(a, b, st.at(0, WIDE)));
    if (!hit) { m.wall(...b, ...a, tunnel, stone); return; }
    const { at } = hit;
    m.wall(...at(-LONG, WIDE), ...a, tunnel, stone);
    m.wall(...b, ...at(LONG, WIDE), tunnel, stone);
    const platform = m.sector({ heightfloor: 0, heightceiling: TUNNEL, texturefloor: hit.floor, textureceiling: "CEIL3_5", lightlevel: 192 });
    const edge = { texturebottom: "STONE3" }, tile = { texturemiddle: "BRICK1" };
    for (const [p, q] of [[at(LONG, WIDE), at(LONG, EDGE)], [at(LONG, EDGE), at(-LONG, EDGE)], [at(-LONG, EDGE), at(-LONG, WIDE)]]) m.opening(...p, ...q, tunnel, platform, edge, {});
    m.wall(...at(LONG, WIDE), ...at(LONG, DEEP), platform, tile);
    m.wall(...at(-LONG, DEEP), ...at(-LONG, WIDE), platform, tile);
    // [Doruk-Aksoy] The back wall, its sign in the middle.
    m.wall(...at(LONG, DEEP), ...at(128, DEEP), platform, tile);
    m.wall(...at(128, DEEP), ...at(-128, DEEP), platform, { texturemiddle: hit.sign });
    m.wall(...at(-128, DEEP), ...at(-LONG, DEEP), platform, tile);
    for (const along of [-320, 0, 320]) {
      const post = [[-12, 188], [-12, 212], [12, 212], [12, 188]].map(([u, v]) => at(along + u, v));
      post.forEach((p, k) => m.wall(...p, ...post[(k + 1) % 4], platform, { texturemiddle: "METAL2" }));
      const [lx, ly] = at(along + 160, 230);
      m.thing({ x: lx, y: ly, height: 120, angle: 0, type: POINT_LIGHT, arg0: hit.light[0], arg1: hit.light[1], arg2: hit.light[2], arg3: 220 });
    }
    const [bx, by] = at(-200, 300);
    m.thing({ x: bx, y: by, angle: 0, type: THING.ExplosiveBarrel });
  });
  // [Doruk-Aksoy] Lamps along the tunnel, one at each corner's middle and between.
  inner.forEach(([x, y], i) => { if (i % 7 === 3) m.thing({ x, y, height: 110, angle: 0, type: POINT_LIGHT, arg0: 255, arg1: 150, arg2: 60, arg3: 200 }); });
  // [Doruk-Aksoy] The route's spots by their TIDs, their first argument the wait.
  ROUTE.forEach(([x, y, wait], i) => m.thing({ x, y, angle: 0, type: MAP_SPOT, id: CAR.spots + i, arg0: wait }));

  const [sx, sy] = ROUTE[0], places = [0, 1, 2].map((i) => [sx + CAR.space * (1 - i), sy, 0]), cars = places.map((at, i) => addCar(m, tunnel, i, places.length, at));
  const shown = [[FLOORS.roof, [230, 233, 234, CAR.tag, CAR.tag + 1, CAR.tag + 2]], [FLOORS.head, [231, CAR.doorway, CAR.doorway + 1, CAR.doorway + 2]], [FLOORS.rail, [233]], [FLOORS.bar, [234]]];
  if (Object.values(FLOORS).length !== shown.length) throw new Error("a 3D floor has no control sector");
  places.forEach(([x, y], i) => { const lamps = lampsOf(i, x, y); shown.push([lamps, [lamps.tag]]); });
  shown.forEach(([f, tags], k) => {
    const x = 1000 + 200 * k, y = 1000, count = Math.max(4, tags.length);
    const corner = (i) => [Math.round(x + 48 * Math.cos(-2 * Math.PI * i / count)), Math.round(y + 48 * Math.sin(-2 * Math.PI * i / count))];
    const s = m.sector({ heightfloor: f.floor, heightceiling: f.ceiling, texturefloor: f.texturefloor, textureceiling: f.textureceiling, lightlevel: 208, ...(f.xpanningfloor === undefined ? {} : { xpanningfloor: f.xpanningfloor, ypanningfloor: f.ypanningfloor }) });
    for (let i = 0; i < count; i++) m.wall(...corner(i), ...corner(i + 1), s, { texturemiddle: f.side }, tags[i] ? { special: SPECIAL.Sector_Set3DFloor, arg0: tags[i], arg1: SOLID, arg3: 255 } : {});
  });
  const seat = (car, x, y, props) => { const [px, py] = cars[car].place([x, y]); m.thing({ x: px, y: py, angle: 0, ...props }); };
  if (passengers) {
    seat(0, 50, 0, { type: THING.ExplosiveBarrel, id: 50 });
    seat(1, -48, 0, { type: 3004, id: 51, dormant: true });
    seat(2, 0, 0, { type: 3001, id: 52, dormant: true });
    seat(2, -104, 0, { type: THING.ExplosiveBarrel, id: 53 });
  }
  const [px, py] = stations[0].at(0, 150);
  m.thing({ x: px, y: py, angle: 90, type: 1 });
  return m;
}

export const trainPk3 = (options) => pk3([{ name: "maps/MAP01.wad", data: wad(mapLumps("MAP01", buildTrain(options))) },
  { name: "acs/train.o", data: fs.readFileSync(path.join(here, "train.o")) }, { name: "LOADACS.txt", data: "train\n" }]);
