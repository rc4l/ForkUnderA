// [Doruk-Aksoy] ID24's line specials 2048-2056 and 2082-2086 (features/id24-specials) in a Doom-format map: exit 0 when the server and every client and a late joiner
// hold each tagged sector's floor and ceiling offsets and rotation as Woof! sets them at load, and each two-sided scroller moves its back side as fast the other way.
//
// usage:  node scenarios/id24specials.mjs
//         fuactl scenarios id24specials --side lan --cvar fua_debug_netdrop=218   leaves SVC_DOSCROLLER unsent, which fails the clients' back sides
import { runScenarioIfMain, compareNetplay } from "../src/template.mjs";
import { who, result, NET_CONFIGS, addPlayerStarts } from "../src/netacs.mjs";
import { addClient } from "../src/netplay.mjs";
import { UdmfMap, wad, doomMapLumps } from "../src/udmf.mjs";
import * as cap from "../src/capture.mjs";

const HALL = { heightfloor: 0, heightceiling: 192, texturefloor: "FLOOR4_8", textureceiling: "CEIL3_5", lightlevel: 160 };

// [Doruk-Aksoy] Each flat case: its special, the special line's direction, and what Woof's EV_RotateOffsetFlat leaves: [x, y] offsets per plane and each plane's rotation in degrees.
export const FLATS = [
  { name: "2054 offset and turn the floor", special: 2054, d: [64, 64], floor: [-64, 64], ceiling: [0, 0], rotation: [315, 0] },
  { name: "2049 offset the ceiling", special: 2049, d: [-16, 32], floor: [0, 0], ceiling: [16, 32], rotation: [0, 0] },
  { name: "2053 turn both", special: 2053, d: [-64, 0], floor: [0, 0], ceiling: [0, 0], rotation: [180, 180] },
  { name: "2056 offset and turn both", special: 2056, d: [0, -64], floor: [0, -64], ceiling: [0, -64], rotation: [90, 90] },
];

// [Doruk-Aksoy] Each wall case: its special, the control line's own front offsets (2084's speed is them over 8), and the x and y each side of the scrolled line moves a tic.
export const WALLS = [
  { name: "2082 left", special: 2082, front: [1, 0], back: [-1, 0] },
  { name: "2083 right", special: 2083, front: [-1, 0], back: [1, 0] },
  { name: "2084 tagged", special: 2084, control: [16, 8], front: [-2, 1], back: [2, 1] },
];
const SCROLL_TAG = 50;

// [Doruk-Aksoy] A room holding a block per flat case, each tagged 1 + its index, with its special on a line of its own inside the room; then each wall case's two-sided line, whose side indices it records.
export function buildMap() {
  const m = new UdmfMap();
  const room = m.room(0, 0, 1024, 768, HALL, () => ({ side: { texturemiddle: "STARTAN2" } }));
  FLATS.forEach((c, i) => {
    c.sector = m.block(64 + i * 224, 448, 192 + i * 224, 576, { ...HALL, id: 1 + i }, room);
    const [x, y] = [128 + i * 224, 672];
    m.opening(x, y, x + c.d[0], y + c.d[1], room, room, {}, {}, { special: c.special, tag: 1 + i });
  });
  WALLS.forEach((c, i) => {
    const [x, y] = [64 + i * 320, 192];
    c.sides = [m.sides.length, m.sides.length + 1];
    m.opening(x, y, x + 128, y, room, room, { texturemiddle: "MIDGRATE" }, { texturemiddle: "MIDGRATE" },
      c.control ? { tag: SCROLL_TAG + i } : { special: c.special });
    if (c.control) m.opening(x, y + 96, x + 128, y + 96, room, room, { offsetx: c.control[0], offsety: c.control[1] }, {}, { special: c.special, tag: SCROLL_TAG + i });
  });
  m.thing({ x: 512, y: 64, angle: 90, type: 1 });
  addPlayerStarts(m, [[576, 64], [640, 64], [704, 64]]);
  return m;
}

export function buildWad() {
  return wad(doomMapLumps("MAP01", buildMap()));
}

const near = (a, b, tol) => typeof a === "number" && Math.abs(a - b) <= tol;
const turn = (deg, want) => typeof deg === "number" && Math.abs(((deg - want + 540) % 360) - 180) <= 0.01;

// [Doruk-Aksoy] What a machine's sector rows get wrong of the flat cases.
export function judgeFlats(rows) {
  const byIndex = new Map((rows || []).map((r) => [r.i, r]));
  return FLATS.flatMap((c) => {
    const r = byIndex.get(c.sector);
    if (!r) return [`${c.name}: no sector read`];
    const want = [...c.floor, ...c.ceiling];
    const faults = [];
    // [Doruk-Aksoy] Rotation is judged even without offsets, which a build before them leaves out.
    if (!Array.isArray(r.offsets)) faults.push(`${c.name}: no offsets read`);
    else if (!want.every((v, k) => near(r.offsets[k], v, 0.001))) faults.push(`${c.name}: offsets ${JSON.stringify(r.offsets)}, not ${JSON.stringify(want)}`);
    if (!c.rotation.every((v, k) => turn(r.rotation?.[k], v))) faults.push(`${c.name}: rotation ${JSON.stringify(r.rotation)}, not ${JSON.stringify(c.rotation)}`);
    return faults;
  });
}

// [Doruk-Aksoy] What two side readings `tics` apart get wrong of each wall case's speeds, a side's mid offsets being parts 2 and 3.
export function judgeWalls(before, after, tics) {
  const at = (rows) => new Map((rows || []).map((r) => [r.i, r]));
  const [a, b] = [at(before), at(after)];
  if (!(tics > 0)) return [`no tics passed between the readings`];
  return WALLS.flatMap((c) => c.sides.flatMap((side, k) => {
    const [ra, rb] = [a.get(side), b.get(side)];
    const label = `${c.name}'s ${k ? "back" : "front"} side`;
    if (!Array.isArray(ra?.offsets) || !Array.isArray(rb?.offsets)) return [`${label}: no offsets read`];
    const speed = [(rb.offsets[2] - ra.offsets[2]) / tics, (rb.offsets[3] - ra.offsets[3]) / tics];
    const want = k ? c.back : c.front;
    return want.every((v, j) => near(speed[j], v, 0.05)) ? [] : [`${label} moves ${speed.map((v) => v.toFixed(3)).join(", ")} a tic, not ${want.join(", ")}`];
  }));
}

export async function judgeNetplay(set, label, opts, deps = {}) {
  const { waitTics = cap.waitTics, join = addClient } = deps;
  const sc = set.server.c;
  const read = async (m, cmd, key, count) => (await m.c.rpc(cmd, { first: 0, count, offsets: true }).catch(() => null)) || { [key]: [] };
  const sideCount = 1 + Math.max(...WALLS.flatMap((c) => c.sides));
  const faults = [];
  const joiner = await join(set, { role: "latejoin" });
  await waitTics(sc, 10);
  for (const m of new Set([set.server, ...set.clients, joiner])) {
    faults.push(...judgeFlats((await read(m, "world.sectorstate", "sectors", 1 + FLATS.length)).sectors).map((f) => `${who(m)}: ${f}`));
    const before = await read(m, "world.sidestate", "sides", sideCount);
    await waitTics(m.c, 35);
    const after = await read(m, "world.sidestate", "sides", sideCount);
    faults.push(...judgeWalls(before.sides, after.sides, (after.tic ?? 0) - (before.tic ?? 0)).map((f) => `${who(m)}: ${f}`));
  }
  return result(label, faults, "each tagged plane's offsets and rotation are Woof's on the server and every client and a late joiner, and each scroller moves both sides");
}

export const CONFIGS = NET_CONFIGS;

runScenarioIfMain(import.meta.url, () => ({ name: "id24specials", wad: buildWad(), maps: ["MAP01"], configs: CONFIGS, judgeNetplay }), compareNetplay);
