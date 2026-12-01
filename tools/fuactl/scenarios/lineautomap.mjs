// [Doruk-Aksoy] UZDoom's action specials 281 to 283 (features/line-specials): exit 0 when Line_SetAutomapFlags sets and clears a line's
// automap flags, Line_SetAutomapStyle gives a line its style and Polyobj_StopSound silences a polyobject still turning, each run as a
// barrel's death special. The build before ran none of them, leaving the flags, the style and the hum as they were.
//
// usage:  node scenarios/lineautomap.mjs
import { UdmfMap, wad, mapLumps } from "../src/udmf.mjs";
import { acsScripts, callSpecial, PCD, SCRIPT } from "../src/acs.mjs";
import { SPECIAL, THING, ENGINE_THING } from "../src/doomnums.mjs";
import { runScenarioIfMain, compareEachLaunch } from "../src/template.mjs";
import * as cap from "../src/capture.mjs";

const ROOM = { heightfloor: 0, heightceiling: 256, texturefloor: "FLOOR4_8", textureceiling: "CEIL3_5", lightlevel: 192 };
const WALL = () => ({ side: { texturemiddle: "STARTAN2" } });

// [Doruk-Aksoy] The line flags the specials name, as doomdata.h numbers them.
export const ML = { SECRET: 0x20, DONTDRAW: 0x80, REVEALED: 0x40000000 };
export const BARREL_TID = 50;
export const POLY = 1;
// [Doruk-Aksoy] The polyobject's hum: door sequence 9, a stone-move sound repeating under a name of its own.
export const HUM = "zx/polyhum";
export const SNDINFO = `${HUM} dsstnmov\n`;
export const SNDSEQ = `:ZxPolyHum\n  door 9\n  playrepeat ${HUM}\nend\n`;

// [Doruk-Aksoy] Each test line: its id, how the map starts it and what its barrel's special does to it.
export const LINES = [
  { name: "a hidden line made secret, revealed and mapped", id: 5, start: { dontdraw: true }, special: 281, args: [1 | 4 | 8, 2],
    flags: ML.SECRET | ML.REVEALED, mapped: 1, style: 0 },
  { name: "a line given the secret wall style", id: 6, start: {}, special: 282, args: [7], flags: 0, mapped: 0, style: 7 },
  { name: "a mapped line unmapped", id: 7, start: { mapped: true }, special: 281, args: [0, 4], flags: 0, mapped: 0, style: 0 },
];

// [Doruk-Aksoy] The player's room with the turning polyobject, and apart from it a closed room no view reaches, where the test lines and the barrels stand.
export function buildAutomapMap() {
  const m = new UdmfMap();
  m.room(0, 0, 768, 512, ROOM, WALL);
  m.thing({ x: 384, y: 96, angle: 90, type: 1 });
  const tpl = m.room(1024, 0, 1280, 256, ROOM, WALL);
  const side = { texturemiddle: "BIGDOOR1" };
  m.wall(1088, 124, 1216, 124, tpl, side, { special: SPECIAL.Polyobj_StartLine, arg0: POLY, arg2: 9 });
  m.wall(1216, 124, 1216, 132, tpl, side);
  m.wall(1216, 132, 1088, 132, tpl, side);
  m.wall(1088, 132, 1088, 124, tpl, side);
  m.thing({ x: 1152, y: 128, angle: 1, type: ENGINE_THING.PolyAnchor });
  m.thing({ x: 384, y: 320, angle: 1, type: ENGINE_THING.PolySpawn });
  // [Doruk-Aksoy] The closed room's west wall split in one segment a test line, and a barrel each.
  const lab = m.sector(ROOM);
  const x0 = 2048, x1 = 2560, y0 = 0, y1 = 512;
  const indices = LINES.map((l, k) => m.wall(x0, y0 + 128 * k, x0, y0 + 128 * (k + 1), lab, WALL().side, { id: l.id, ...l.start }));
  m.wall(x0, y0 + 128 * LINES.length, x0, y1, lab, WALL().side);
  m.wall(x0, y1, x1, y1, lab, WALL().side);
  m.wall(x1, y1, x1, y0, lab, WALL().side);
  m.wall(x1, y0, x0, y0, lab, WALL().side);
  LINES.forEach((l, k) => {
    const a = [l.id, ...l.args, 0, 0, 0, 0].slice(0, 5);
    m.thing({ x: 2304, y: 64 + 128 * k, angle: 0, type: THING.ExplosiveBarrel, id: BARREL_TID, special: l.special, arg0: a[0], arg1: a[1], arg2: a[2], arg3: a[3], arg4: a[4] });
  });
  m.thing({ x: 2432, y: 448, angle: 0, type: THING.ExplosiveBarrel, id: BARREL_TID, special: 283, arg0: POLY });
  return { map: m, indices };
}

// [Doruk-Aksoy] Script 1 turns the polyobject for good (Polyobj_RotateLeft, angle 255); script 2 kills the barrels (Thing_Damage).
export function buildScripts() {
  return [
    { code: [...callSpecial(SPECIAL.Polyobj_RotateLeft, [POLY, 8, 255]), PCD.TERMINATE], type: SCRIPT.CLOSED, number: 1 },
    { code: [...callSpecial(SPECIAL.Thing_Damage, [BARREL_TID, 1000, 0]), PCD.TERMINATE], type: SCRIPT.CLOSED, number: 2 },
  ];
}

export function buildAutomapWad() {
  const { map } = buildAutomapMap();
  return wad([{ name: "SNDINFO", data: Buffer.from(SNDINFO, "latin1") }, { name: "SNDSEQ", data: Buffer.from(SNDSEQ, "latin1") },
    ...mapLumps("MAP01", map, { behavior: acsScripts(buildScripts()) })]);
}

export const LINE_INDICES = buildAutomapMap().indices;

// [Doruk-Aksoy] Whether a listsoundchannels log holds the hum.
export const humming = (log) => String(log).split("\n").some((l) => l.startsWith(`${HUM} at `));

// [Doruk-Aksoy] Each test line's row from world.linestate, or null.
export async function readLines(c) {
  return Promise.all(LINE_INDICES.map(async (i) => ((await c.rpc("world.linestate", { first: i, count: 1 }).catch(() => null))?.lines || [])[0] || null));
}

// [Doruk-Aksoy] What is wrong with a machine's test lines: their flags and style, and their mapped bit where `mapped` asks.
export function judgeLines(rows, { mapped = true } = {}) {
  return LINES.flatMap((l, k) => {
    const r = rows[k];
    if (!r) return [`${l.name}: no row`];
    const out = [];
    const want = l.flags & (ML.SECRET | ML.DONTDRAW | ML.REVEALED);
    if ((r.flags & (ML.SECRET | ML.DONTDRAW | ML.REVEALED)) !== want) out.push(`${l.name}: automap flags ${r.flags & (ML.SECRET | ML.DONTDRAW | ML.REVEALED)}, not ${want}`);
    if (r.automapStyle !== l.style) out.push(`${l.name}: style ${r.automapStyle}, not ${l.style}`);
    if (mapped && r.mapped !== l.mapped) out.push(`${l.name}: mapped ${r.mapped}, not ${l.mapped}`);
    return out;
  });
}

export async function judgeLaunch(c, inst, label) {
  await cap.waitTics(c, 10);
  await cap.exec(c, "puke 1", { quietMs: 100 });
  await cap.waitTics(c, 20);
  const faults = humming(await cap.exec(c, "listsoundchannels", { quietMs: 300 })) ? [] : ["the turning polyobject never hummed"];
  await cap.exec(c, "puke 2", { quietMs: 100 });
  await cap.waitTics(c, 20);
  if (humming(await cap.exec(c, "listsoundchannels", { quietMs: 300 }))) faults.push("Polyobj_StopSound (283) left the polyobject humming");
  faults.push(...judgeLines(await readLines(c)));
  return { line: faults.length ? `FAIL ${label}: ${faults.join("; ")}` : `PASS ${label}: the automap flags and style are set and the polyobject's hum stopped`, failed: faults.length ? 1 : 0 };
}

export const SIDES = [{ name: "vk" }];

runScenarioIfMain(import.meta.url, () => ({ name: "lineautomap", wad: buildAutomapWad(), maps: ["MAP01"], sides: SIDES, judgeLaunch }), compareEachLaunch);
