// [Doruk-Aksoy] A room whose shipped GL nodes leave a square of it in no subsector, as ZDBSP's do on very detailed maps (ZDCMP2's cavern ceiling), UZDoom against ours: exit 0 when the floor and ceiling there are drawn, not a hole onto what lies behind.
//
// usage:  node scenarios/nodehole.mjs [port]
import { UdmfMap, wad, mapLumps } from "../src/udmf.mjs";
import { runScenarioIfMain } from "../src/template.mjs";

const SIZE = 1024, LO = 384, HI = 640;
const NO_SEG = 0xffffffff, NO_LINE = 0xffff;
const SUBSECTOR = 0x80000000;

// [Doruk-Aksoy] The four subsectors around the hole, each its corners clockwise from a wall's start; an edge along the hole has no partner.
export const SUBSECTORS = [
  [[0, 0], [0, SIZE], [LO, SIZE], [LO, HI], [LO, LO], [LO, 0]],
  [[LO, SIZE], [SIZE, SIZE], [SIZE, HI], [HI, HI], [LO, HI]],
  [[SIZE, HI], [SIZE, 0], [HI, 0], [HI, LO], [HI, HI]],
  [[HI, 0], [LO, 0], [LO, LO], [HI, LO]],
];
// [Doruk-Aksoy] Three lines pinwheel round it, [x, y, dx, dy, right child, left child], the last with the hole on the left as part of the bottom piece's side.
const NODES = [
  [LO, 0, 0, SIZE, 1, SUBSECTOR | 0],
  [LO, HI, HI, 0, 2, SUBSECTOR | 1],
  [HI, 0, 0, HI, SUBSECTOR | 2, SUBSECTOR | 3],
];

// [Doruk-Aksoy] An XGLN lump: the vertices past the map's own, the subsectors' sizes, their edges and the nodes, the root last.
export function nodesLump(m, subsectors, nodes) {
  const orig = m.vertices.length;
  const at = new Map(m.vertices.map((v, i) => [`${v.x},${v.y}`, i]));
  const fresh = [];
  const vertex = ([x, y]) => {
    const key = `${x},${y}`;
    if (!at.has(key)) { at.set(key, orig + fresh.length); fresh.push([x, y]); }
    return at.get(key);
  };
  const edges = subsectors.flatMap((s) => s.map((p, i) => [p, s[(i + 1) % s.length]]));
  // [Doruk-Aksoy] The wall an edge lies on: both its ends on the line, which every wall here is axis-aligned for.
  const lineOf = ([a, b]) => m.lines.findIndex((l) => {
    const p = m.vertices[l.v1], q = m.vertices[l.v2];
    return (p.x === q.x && a[0] === p.x && b[0] === p.x) || (p.y === q.y && a[1] === p.y && b[1] === p.y);
  });
  const same = (p, q) => p[0] === q[0] && p[1] === q[1];
  const ids = edges.map(([a]) => vertex(a));
  const out = Buffer.alloc(4 + 8 + fresh.length * 8 + 4 + subsectors.length * 4 + 4 + edges.length * 11 + 4 + nodes.length * 32);
  let o = out.write("XGLN", 0, "latin1");
  const u32 = (v) => { o = out.writeUInt32LE(v >>> 0, o); };
  const i16 = (v) => { o = out.writeInt16LE(v, o); };
  u32(orig); u32(fresh.length);
  for (const [x, y] of fresh) { o = out.writeInt32LE(x * 65536, o); o = out.writeInt32LE(y * 65536, o); }
  u32(subsectors.length);
  for (const s of subsectors) u32(s.length);
  u32(edges.length);
  edges.forEach(([a, b], i) => {
    u32(ids[i]);
    const partner = edges.findIndex(([c, d]) => same(a, d) && same(b, c));
    u32(partner < 0 ? NO_SEG : partner);
    const line = lineOf([a, b]);
    o = out.writeUInt16LE(line < 0 ? NO_LINE : line, o);
    o = out.writeUInt8(0, o);
  });
  // [Doruk-Aksoy] Stored children first, so the root ends the list, its boxes the whole room.
  u32(nodes.length);
  for (const [x, y, dx, dy, right, left] of [...nodes].reverse()) {
    for (const v of [x, y, dx, dy]) i16(v);
    for (let side = 0; side < 2; side++) for (const v of [SIZE, 0, 0, SIZE]) i16(v);
    for (const child of [right, left]) u32(child >= SUBSECTOR || child < 0 ? child : nodes.length - 1 - child);
  }
  return out;
}

export function buildNodeHoleMap() {
  const m = new UdmfMap();
  m.room(0, 0, SIZE, SIZE, { heightfloor: 0, heightceiling: 256, texturefloor: "FLAT14", textureceiling: "FLAT14", lightlevel: 255 },
    () => ({ side: { texturemiddle: "STARTAN2" } }));
  m.thing({ x: 512, y: 128, angle: 90, type: 1 });
  return m;
}

export function buildNodeHoleWad() {
  const m = buildNodeHoleMap();
  return wad(mapLumps("MAP01", m, { extra: [{ name: "ZNODES", data: nodesLump(m, SUBSECTORS, NODES) }] }));
}

// [Doruk-Aksoy] Down at the hole's floor and up at its ceiling from the bottom piece, and across it from the left one.
export const VANTAGES = [
  { name: "floor", at: { x: 512, y: 192, z: 0, angle: 90, pitch: 10 } },
  { name: "ceiling", at: { x: 512, y: 192, z: 0, angle: 90, pitch: -30 } },
  { name: "across", at: { x: 128, y: 512, z: 0, angle: 0, pitch: 10 } },
];
// [Doruk-Aksoy] Inside the hole as each vantage sees it, in a flat no sky shares a colour with.
export const BOXES = { MAP01: {
  floor: { box: [0.4, 0.44, 0.6, 0.51], vantage: "floor", ceiling: 6 },
  ceiling: { box: [0.41, 0.3, 0.59, 0.54], vantage: "ceiling", ceiling: 6 },
  across: { box: [0.4, 0.43, 0.6, 0.475], vantage: "across", ceiling: 6 },
} };

runScenarioIfMain(import.meta.url, () => ({ name: "nodehole", wad: buildNodeHoleWad(), maps: ["MAP01"], vantages: VANTAGES, boxes: BOXES }));
