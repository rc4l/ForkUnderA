// [Doruk-Aksoy] UZDoom's destructible geometry (features/destructible): a room per case, its line, plane or 3D floor damaged by a scripted hitscan, rail, missile or
// explosion; exit 0 when every health and every death or damage special's effect script 1 logs is UZDoom's. The build before has none of it.
//
// usage:  node scenarios/destructible.mjs
//         node scenarios/destructible.mjs --uzdoom     UZDoom (FUACTL_UZDOOM): the same map's numbers, the reference
import fs from "node:fs";
import os from "node:os";
import path from "node:path";
import { fileURLToPath } from "node:url";
import { UdmfMap, wad, mapLumps } from "../src/udmf.mjs";
import { acsScripts, callFunc, ACSF, PCD, SCRIPT } from "../src/acs.mjs";
import { runScenarioIfMain, compareEachLaunch } from "../src/template.mjs";
import { runUzdoom } from "../src/uzdoom.mjs";
import * as cap from "../src/capture.mjs";

const GET_SECTOR_HEALTH = 212, GET_LINE_HEALTH = 213;
const PCD_SPAWN = 149, PCD_SPAWNPROJECTILE = 280;
const MAPSPOT = 9001, SECACT_DAMAGE_FLOOR = 9600;
const FLOOR_LOWER = 20, FLOOR_RAISE = 23, LINE_HORIZON = 9, SET_3D_FLOOR = 160, LINE_SETHEALTH = 150, SECTOR_SETHEALTH = 151;
// [Doruk-Aksoy] ACS angles and pitches as fractions of a turn, 65536 a whole one; north, 45 degrees down and up.
const NORTH = 16384, DOWN = 8192, UP = -8192;
export const STRINGS = ["health", " ", "ZxBolt", "ZxBlast", "ZxRailer"];
const S_BOLT = 2, S_BLAST = 3, S_RAILER = 4;
export const DECORATE = `actor ZxBolt
{
  Radius 4
  Height 4
  Speed 20
  Damage (20)
  PROJECTILE
  States
  {
  Spawn:
    TNT1 A -1
    Stop
  Death:
    TNT1 A 1
    Stop
  }
}
actor ZxBlast
{
  +NOGRAVITY
  +NOBLOCKMAP
  States
  {
  Spawn:
    TNT1 A 1
    TNT1 A 1 A_Explode(64, 128)
    Stop
  }
}
actor ZxRailer
{
  +NOGRAVITY
  +NOBLOCKMAP
  States
  {
  Spawn:
    TNT1 A 1
    TNT1 A 1 A_CustomRailgun(15)
    Stop
  }
}
`;

const ROOM = 1024, W = 512, H = 512;
const base = (i) => i * ROOM;
const SPOT_TID = (i) => 100 + i;
const LINE_ID = (i) => 100 + i;
const TAG = (i) => 100 + i;          // [Doruk-Aksoy] a case's room
const TARGET = (i) => 300 + i;       // [Doruk-Aksoy] a sector a special moves
const CONTROL = (i) => 500 + i;      // [Doruk-Aksoy] a 3D floor's control sector
const fx = (v) => v * 65536;

const shot = (pitch = 0, damage = 10) => (i) => [...callFunc(ACSF.LineAttack, [SPOT_TID(i), NORTH, pitch, damage]), PCD.DROP];
const bolt = (vspeed = 0) => (i) => [PCD.PUSHNUMBER, SPOT_TID(i), PCD.PUSHNUMBER, S_BOLT, PCD.PUSHNUMBER, 64, PCD.PUSHNUMBER, 160, PCD.PUSHNUMBER, vspeed,
  PCD.PUSHNUMBER, 0, PCD.PUSHNUMBER, 0, PCD_SPAWNPROJECTILE];
const spawnAt = (cls, x, y, z, angle = 64) => (i) => [PCD.PUSHNUMBER, cls, PCD.PUSHNUMBER, fx(base(i) + x), PCD.PUSHNUMBER, fx(y), PCD.PUSHNUMBER, fx(z),
  PCD.PUSHNUMBER, 0, PCD.PUSHNUMBER, angle, PCD_SPAWN, PCD.DROP];
const lineHealth = (i, k = 0) => ({ kind: "line", id: LINE_ID(i) + k * 1000 });
const sectorHealth = (tag, part) => ({ kind: "sector", tag, part });
const floorOf = (tag) => ({ kind: "floor", tag });

// [Doruk-Aksoy] Each case: its room's own keys, the north wall's line keys, what else it builds, what script 1 does to it and what it reads back;
// [Doruk-Aksoy] a map spot shooting a line special needs monsteractivate, as any non-player activator does.
export const CASES = [
  { name: "a hitscan on a wall", north: { health: 100 }, act: shot(), reads: (i) => [lineHealth(i)] },
  { name: "a hitscan on one of a group of two lines", north: { health: 30, healthgroup: 7 }, east: { health: 30, healthgroup: 7 }, act: shot(),
    reads: (i) => [lineHealth(i), lineHealth(i, 1)] },
  { name: "a death special lowering a floor", north: { health: 10, special: FLOOR_LOWER, arg0: "TARGET", arg1: 64, arg2: 32, deathspecial: true, monsteractivate: true }, target: true,
    act: shot(), reads: (i) => [lineHealth(i), floorOf(TARGET(i))] },
  { name: "a damage special each hit", north: { health: 100, special: FLOOR_RAISE, arg0: "TARGET", arg1: 64, arg2: 8, damagespecial: true, repeatspecial: true, monsteractivate: true },
    target: true, act: (i) => [...shot()(i), PCD.DELAYDIRECT, 4, ...shot()(i)], reads: (i) => [lineHealth(i), floorOf(TARGET(i))] },
  { name: "a hitscan on a ledge's lower tier", ledge: { heightfloor: 48, healthfloor: 50 }, act: shot(), reads: (i) => [sectorHealth(TARGET(i), 0)] },
  { name: "a hitscan on the floor", room: { healthfloor: 50 }, act: shot(DOWN), reads: (i) => [sectorHealth(TAG(i), 0)] },
  { name: "a sky ceiling staying whole", room: { healthceiling: 50, textureceiling: "F_SKY1" }, act: shot(UP), reads: (i) => [sectorHealth(TAG(i), 1)] },
  { name: "a horizon line staying whole", north: { health: 50, special: LINE_HORIZON }, act: shot(), reads: (i) => [lineHealth(i)] },
  { name: "a sector action on floor damage", room: { healthfloor: 50 }, target: true, action: { special: FLOOR_LOWER, arg0: "TARGET", arg1: 64, arg2: 16 },
    act: shot(DOWN), reads: (i) => [sectorHealth(TAG(i), 0), floorOf(TARGET(i))] },
  { name: "a rail into a wall", north: { health: 100 }, act: spawnAt(S_RAILER, 256, 64, 16), reads: (i) => [lineHealth(i)] },
  { name: "a missile into a wall", north: { health: 100 }, act: bolt(), reads: (i) => [lineHealth(i)] },
  { name: "a missile into the floor", room: { healthfloor: 50 }, spotHeight: 48, act: bolt(-40), reads: (i) => [sectorHealth(TAG(i), 0)] },
  { name: "an explosion 64 from a wall", north: { health: 100 }, act: spawnAt(S_BLAST, 256, 448, 32), reads: (i) => [lineHealth(i)] },
  { name: "an explosion with a pillar between it and the wall", north: { health: 100 }, pillar: true, act: spawnAt(S_BLAST, 256, 400, 32), reads: (i) => [lineHealth(i)] },
  { name: "an explosion 32 over its own floor", room: { healthfloor: 50 }, act: spawnAt(S_BLAST, 256, 256, 32), reads: (i) => [sectorHealth(TAG(i), 0)] },
  { name: "Line_SetHealth and Sector_SetHealth", north: { health: 5 }, room: { healthceiling: 5 },
    act: (i) => [PCD.PUSHNUMBER, LINE_ID(i), PCD.PUSHNUMBER, 77, PCD.LSPEC1 + 1, LINE_SETHEALTH, PCD.PUSHNUMBER, TAG(i), PCD.PUSHNUMBER, 1, PCD.PUSHNUMBER, 66,
      PCD.LSPEC1 + 2, SECTOR_SETHEALTH], reads: (i) => [lineHealth(i), sectorHealth(TAG(i), 1)] },
  { name: "a hitscan on a 3D floor's side", floor3d: { health3d: 40 }, act: shot(), reads: (i) => [sectorHealth(CONTROL(i), 2)] },
];
export const READS = CASES.flatMap((c, i) => c.reads(i).map((r) => ({ c, i, r })));

const lineKeys = (keys, i) => keys ? Object.fromEntries(Object.entries(keys).map(([k, v]) => [k, v === "TARGET" ? TARGET(i) : v])) : {};

export function buildDestructibleMap() {
  const m = new UdmfMap();
  const plain = { texturemiddle: "STARTAN2" };
  CASES.forEach((c, i) => {
    const x = base(i);
    const roomProps = { heightfloor: 0, heightceiling: 128, texturefloor: "FLOOR4_8", textureceiling: "CEIL3_5", lightlevel: 192, id: TAG(i), ...(c.room || {}) };
    const room = m.room(x, 0, x + W, H, roomProps, (edge) => {
      if (edge === "north") return { side: plain, line: { id: LINE_ID(i), ...lineKeys(c.north, i) } };
      if (edge === "east" && c.east) return { side: plain, line: { id: LINE_ID(i) + 1000, ...lineKeys(c.east, i) } };
      return { side: plain };
    });
    const edge = { texturetop: "STARTAN2", texturebottom: "STARTAN2", texturemiddle: "-" };
    if (c.target) m.block(x + 32, 32, x + 96, 96, { heightfloor: 0, heightceiling: 128, texturefloor: "FLOOR4_8", textureceiling: "CEIL3_5", lightlevel: 192, id: TARGET(i) }, room,
      () => edge, () => edge);
    if (c.ledge) m.block(x + 128, 384, x + 384, 480, { heightfloor: 0, heightceiling: 128, texturefloor: "FLOOR4_8", textureceiling: "CEIL3_5", lightlevel: 192, id: TARGET(i), ...c.ledge },
      room, () => edge, () => edge);
    if (c.pillar) m.block(x + 128, 440, x + 384, 470, { heightfloor: 0, heightceiling: 0, texturefloor: "FLOOR4_8", textureceiling: "CEIL3_5", lightlevel: 192 }, room, () => edge, () => edge);
    if (c.floor3d) {
      // [Doruk-Aksoy] The 3D floor fills a block before the north wall from 0 to 64; its control sector stands apart, its line carrying Sector_Set3dFloor.
      m.block(x + 128, 384, x + 384, 480, { heightfloor: 0, heightceiling: 128, texturefloor: "FLOOR4_8", textureceiling: "CEIL3_5", lightlevel: 192, id: TARGET(i) }, room,
        () => edge, () => edge);
      m.room(x + W + 64, 0, x + W + 192, 128, { heightfloor: 0, heightceiling: 64, texturefloor: "FLOOR4_8", textureceiling: "CEIL3_5", lightlevel: 192, id: CONTROL(i), ...c.floor3d },
        (e) => e === "west" ? { side: plain, line: { special: SET_3D_FLOOR, arg0: TARGET(i), arg1: 1, arg2: 0, arg3: 255 } } : { side: plain });
    }
    if (c.action) m.thing({ x: x + 256, y: 256, angle: 0, type: SECACT_DAMAGE_FLOOR, special: c.action.special, arg0: c.action.arg0 === "TARGET" ? TARGET(i) : c.action.arg0,
      arg1: c.action.arg1, arg2: c.action.arg2 });
    // [Doruk-Aksoy] A missile leaves from its spot's height, so one meant to fall onto the floor starts above it.
    m.thing({ x: x + 256, y: 64, angle: 90, type: MAPSPOT, id: SPOT_TID(i), ...(c.spotHeight ? { height: c.spotHeight } : {}) });
  });
  m.thing({ x: 48, y: 256, angle: 0, type: 1 });
  return m;
}

// [Doruk-Aksoy] Script 1: every case's action, a wait for missiles and blasts to land, then each read logged after "health".
export function buildScript() {
  const read = (r) => r.kind === "line" ? callFunc(GET_LINE_HEALTH, [r.id]) : r.kind === "sector" ? callFunc(GET_SECTOR_HEALTH, [r.tag, r.part])
    : [PCD.PUSHNUMBER, r.tag, PCD.PUSHNUMBER, 0, PCD.PUSHNUMBER, 0, PCD.GETSECTORFLOORZ];
  return [...CASES.flatMap((c, i) => c.act(i)), PCD.DELAYDIRECT, 70, PCD.BEGINPRINT, PCD.PUSHNUMBER, 0, PCD.PRINTSTRING,
    ...READS.flatMap(({ r }) => [PCD.PUSHNUMBER, 1, PCD.PRINTSTRING, ...read(r), PCD.PRINTNUMBER]), PCD.ENDLOG, PCD.TERMINATE];
}

export function buildDestructibleWad() {
  return wad([{ name: "DECORATE", data: Buffer.from(DECORATE, "latin1") },
    ...mapLumps("MAP01", buildDestructibleMap(), { behavior: acsScripts([{ code: buildScript(), type: SCRIPT.CLOSED, number: 1 }], STRINGS) })]);
}

// [Doruk-Aksoy] Script 1's numbers, a floor in map units, or null.
export function parseReads(log) {
  const m = /health((?: -?\d+)+)/.exec(String(log));
  if (!m) return null;
  const n = m[1].trim().split(" ").map(Number);
  return READS.map(({ r }, k) => (r.kind === "floor" ? n[k] / 65536 : n[k]));
}

// [Doruk-Aksoy] What UZDoom's GL logs for each read (`--uzdoom`).
export const UZDOOM_READS = [90, 20, 20, 0, -32, 80, 16, 40, 40, 50, 50, 40, -16, 85, 80, 30, 68, 100, 2, 77, 66, 30];

export function judgeReads(got, want = UZDOOM_READS) {
  if (!got) return ["script 1 logged no numbers"];
  if (!want) return ["no UZDoom reference recorded"];
  return READS.flatMap(({ c, r }, k) => got[k] === want[k] ? [] : [`${c.name}: ${r.kind} ${r.id ?? r.tag}${r.part !== undefined ? ` part ${r.part}` : ""} is ${got[k]}, not UZDoom's ${want[k]}`]);
}

export async function judgeLaunch(c, inst, label) {
  await cap.waitTics(c, 10);
  const log = await cap.exec(c, "puke 1", { quietMs: 4000 });
  const faults = judgeReads(parseReads(log));
  return { line: faults.length ? `FAIL ${label}: ${faults.join("; ")}` : `PASS ${label}: ${CASES.length} cases' health and specials are UZDoom's`, failed: faults.length ? 1 : 0 };
}

export const SIDES = [{ name: "vk" }];
export const UZDOOM_CHAIN = "wait 35;puke 1;wait 140;quit";

if (process.argv.includes("--uzdoom") && process.argv[1] && path.resolve(process.argv[1]) === fileURLToPath(import.meta.url)) {
  const dir = fs.mkdtempSync(path.join(os.tmpdir(), "destructible-uzdoom-"));
  const file = path.join(dir, "destructible.wad");
  fs.writeFileSync(file, buildDestructibleWad());
  const log = runUzdoom({ pk3: file, map: "MAP01", chain: UZDOOM_CHAIN, dir, backend: "gl" });
  const reads = parseReads(log);
  console.log(`UZDoom: ${JSON.stringify(reads)} (${dir})`);
  process.exit(reads ? 0 : 1);
} else {
  runScenarioIfMain(import.meta.url, () => ({ name: "destructible", wad: buildDestructibleWad(), maps: ["MAP01"], sides: SIDES, judgeLaunch }), compareEachLaunch);
}
