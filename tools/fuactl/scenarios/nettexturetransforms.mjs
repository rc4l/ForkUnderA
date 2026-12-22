// [Doruk-Aksoy] Texture offsets, scales and flat rotations in a netgame: the server's script 2 sets fractional and negative wall offsets and scales, flat panning, scales
// and rotation, beside a map's own fractional keys; exit 0 when the server holds each value and every client and a late joiner hold every side and sector as the server does.
//
// usage:  node scenarios/nettexturetransforms.mjs
//         fuactl scenarios nettexturetransforms --side lan --cvar fua_debug_netdrop=ID   leaves one command unsent, which fails
import { runScenarioIfMain, compareNetplay } from "../src/template.mjs";
import { who, result, NET_CONFIGS, addPlayerStarts } from "../src/netacs.mjs";
import { addClient } from "../src/netplay.mjs";
import { UdmfMap, wad, mapLumps } from "../src/udmf.mjs";
import { acsScripts, callSpecial, PCD, SCRIPT } from "../src/acs.mjs";
import { SPECIAL } from "../src/doomnums.mjs";
import * as cap from "../src/capture.mjs";

const fixed = (v) => Math.round(v * 65536);
const NO_CHANGE = 32767 * 65536;
const TOP = 1, MID = 2, BOTTOM = 4, ADD = 8;
const ROOM = { heightfloor: 0, heightceiling: 192, texturefloor: "FLOOR4_8", textureceiling: "CEIL3_5", lightlevel: 160 };
const WALL = { texturemiddle: "STARTAN2" };

// [Doruk-Aksoy] The room's walls by edge: three lines the script changes by ID and one keeping the map's own fractional keys.
export const WALLS = {
  north: { id: 1, side: {} },
  east: { id: 2, side: {} },
  west: { id: 3, side: { offsetx_top: 4.5 } },
  south: { id: 4, side: { scalex_mid: -1.5, offsetx_mid: 7.25, scaley_bottom: 0.3, offsety_top: -2.75 } },
};

// [Doruk-Aksoy] The sectors standing in the room, by tag: four the script changes and one keeping the map's own fractional keys.
export const BLOCKS = [
  { tag: 2, keys: {} },
  { tag: 3, keys: {} },
  { tag: 4, keys: {} },
  { tag: 5, keys: {} },
  { tag: 6, keys: { rotationfloor: 22.5, rotationceiling: 33.3, xscalefloor: -0.6, yscaleceiling: 1.5, xpanningfloor: 0.5, ypanningceiling: -10.25 } },
];

// [Doruk-Aksoy] Script 2's calls, each special with its arguments.
export const CALLS = [
  [SPECIAL.Line_SetTextureOffset, [1, fixed(10.5), fixed(-3.25), 0, MID]],
  [SPECIAL.Line_SetTextureScale, [2, fixed(-0.6), fixed(1.5), 0, TOP | BOTTOM]],
  [SPECIAL.Line_SetTextureOffset, [3, fixed(0.75), NO_CHANGE, 0, TOP | ADD]],
  [SPECIAL.Sector_SetFloorPanning, [2, 3, 25, -1, 50]],
  [SPECIAL.Sector_SetCeilingPanning, [3, 0, 75, 10, 10]],
  [SPECIAL.Sector_SetFloorScale2, [4, fixed(-0.75), fixed(2.5)]],
  [SPECIAL.Sector_SetCeilingScale2, [4, fixed(1.5), fixed(-0.6)]],
  [SPECIAL.Sector_SetRotation, [5, 45, -30]],
];

// [Doruk-Aksoy] What the server must hold after script 2, at entries `at` of a `wall`'s side row or a `block`'s sector row (rotations in degrees).
export const CHECKS = [
  { name: "Line_SetTextureOffset's fractional middle", wall: "north", field: "offsets", at: [2, 3], want: [10.5, -3.25] },
  { name: "Line_SetTextureScale's flipped fractional top", wall: "east", field: "scales", at: [0, 1], want: [-0.6, 1.5] },
  { name: "Line_SetTextureScale's flipped fractional bottom", wall: "east", field: "scales", at: [4, 5], want: [-0.6, 1.5] },
  { name: "an added fraction on the map's fractional top offset", wall: "west", field: "offsets", at: [0], want: [5.25] },
  { name: "the map's own fractional middle scale and offset", wall: "south", field: "scales", at: [2, 5], want: [-1.5, 0.3] },
  { name: "the map's own fractional offsets", wall: "south", field: "offsets", at: [1, 2], want: [-2.75, 7.25] },
  { name: "Sector_SetFloorPanning's fractions", block: 0, field: "offsets", at: [0, 1], want: [3.25, -0.5] },
  { name: "Sector_SetCeilingPanning's fractions", block: 1, field: "offsets", at: [2, 3], want: [0.75, 10.1] },
  { name: "Sector_SetFloorScale2's flipped fraction", block: 2, field: "scale", at: [0, 1], want: [1 / -0.75, 1 / 2.5] },
  { name: "Sector_SetCeilingScale2's flipped fraction", block: 2, field: "scale", at: [2, 3], want: [1 / 1.5, 1 / -0.6] },
  { name: "Sector_SetRotation's turns", block: 3, field: "rotation", at: [0, 1], want: [45, -30] },
  { name: "the map's own fractional rotations", block: 4, field: "rotation", at: [0, 1], want: [22.5, 33.3] },
  { name: "the map's own fractional flat scales", block: 4, field: "scale", at: [0, 3], want: [-0.6, 1.5] },
  { name: "the map's own fractional panning", block: 4, field: "offsets", at: [0, 3], want: [0.5, -10.25] },
];
export const STARTS = [[96, 64], [160, 64], [224, 64]];

// [Doruk-Aksoy] The map, and each wall's side index and each block's sector index in it.
export function buildNetTextureMap() {
  const m = new UdmfMap();
  const sides = {};
  const room = m.room(0, 0, 1536, 512, ROOM, (edge) => ({ side: { ...WALL, ...WALLS[edge].side }, line: { id: WALLS[edge].id } }));
  for (const edge of Object.keys(WALLS)) sides[edge] = m.lines.findIndex((l) => l.id === WALLS[edge].id);
  for (const edge of Object.keys(sides)) sides[edge] = m.lines[sides[edge]].sidefront;
  const sectors = BLOCKS.map((b, i) => m.block(128 + i * 256, 256, 256 + i * 256, 384, { ...ROOM, id: b.tag, ...b.keys }, room));
  m.thing({ x: 32, y: 64, angle: 90, type: 1 });
  addPlayerStarts(m, STARTS);
  const behavior = acsScripts([{ code: [...CALLS.flatMap(([special, args]) => callSpecial(special, args)), PCD.TERMINATE], type: SCRIPT.CLOSED, number: 2 }]);
  return { m, sides, sectors, behavior };
}

export function buildNetTextureWad() {
  const { m, behavior } = buildNetTextureMap();
  return wad(mapLumps("MAP01", m, { behavior }));
}

// [Doruk-Aksoy] Two angles in degrees are the same turn.
const sameTurn = (a, b) => Math.abs((((a - b) % 360) + 540) % 360 - 180) < 0.01;

// [Doruk-Aksoy] The server's faults: each check's values against what script 2 and the map wrote.
export function judgeServer(sides, sectors, map) {
  const faults = [];
  for (const c of CHECKS) {
    const row = c.wall ? sides.get(map.sides[c.wall]) : sectors.get(map.sectors[c.block]);
    const got = c.at.map((k) => row?.[c.field]?.[k]);
    const ok = got.every((g, k) => typeof g === "number" && (c.field === "rotation" ? sameTurn(g, c.want[k]) : Math.abs(g - c.want[k]) < 0.002));
    if (!ok) faults.push(`${c.name} is ${got.join(", ")}, not ${c.want.join(", ")}`);
  }
  return faults;
}

const SIDE_FIELDS = ["scales", "offsets"];
const SECTOR_FIELDS = ["scale", "rotation", "offsets"];

// [Doruk-Aksoy] A machine's faults: every side and sector whose transform differs from the server's.
export function judgeMachine(sides, sectors, server) {
  const differ = (rows, want, fields, kind) => [...want.values()].flatMap((w) => {
    const g = rows.get(w.i);
    const bad = fields.filter((f) => String(g?.[f] ?? "") !== String(w[f] ?? ""));
    return bad.length ? [`${kind} ${w.i}'s ${bad.map((f) => `${f} ${g?.[f] ?? "missing"}`).join(", ")}, not the server's ${bad.map((f) => w[f]).join(" / ")}`] : [];
  });
  return [...differ(sides, server.sides, SIDE_FIELDS, "side"), ...differ(sectors, server.sectors, SECTOR_FIELDS, "sector")];
}

const byIndex = (rows) => new Map((rows || []).map((r) => [r.i, r]));

export async function judgeNetplay(set, label, opts, deps = {}) {
  const { exec = cap.exec, waitTics = cap.waitTics, join = addClient } = deps;
  const sc = set.server.c;
  const read = async (m) => ({
    sides: byIndex((await m.c.rpc("world.sidestate", { first: 0, count: -1, offsets: true }).catch(() => null))?.sides),
    sectors: byIndex((await m.c.rpc("world.sectorstate", { first: 0, count: -1, offsets: true }).catch(() => null))?.sectors),
  });
  await waitTics(sc, 35);
  await exec(sc, "puke 2", { quietMs: 100 });
  await waitTics(sc, 35);
  const map = buildNetTextureMap();
  const server = await read(set.server);
  const faults = judgeServer(server.sides, server.sectors, map).map((f) => `the server: ${f}`);
  const joiner = await join(set, { role: "latejoin" });
  await waitTics(sc, 35);
  for (const m of new Set([...set.clients, joiner])) {
    const got = await read(m);
    faults.push(...judgeMachine(got.sides, got.sectors, server).map((f) => `${who(m)}: ${f}`));
  }
  return result(label, faults, "the server holds script 2's and the map's offsets, scales and rotations, and every client and a late joiner hold each as the server does");
}

export const CONFIGS = NET_CONFIGS;

runScenarioIfMain(import.meta.url, () => ({ name: "nettexturetransforms", wad: buildNetTextureWad(), maps: ["MAP01"], configs: CONFIGS, judgeNetplay }), compareNetplay);
