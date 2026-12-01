// [Doruk-Aksoy] UZDoom's action specials 105, 106 and 256 to 284 (features/line-specials), the gap a floor or ceiling mover stops short by, every floor type's
// crush and the crusher's slowdown: exit 0 when each special, run as a barrel's death special (a stop's mover started by a barrel 35 tics before),
// leaves its tagged sectors' floors and ceilings where UZDoom's leaves them. The build before ran none of them, ignored the gap and slowed no crusher.
//
// usage:  node scenarios/linespecials.mjs
//         node scenarios/linespecials.mjs --uzdoom     UZDoom (FUACTL_UZDOOM): the same map's heights, the reference
import fs from "node:fs";
import os from "node:os";
import path from "node:path";
import { fileURLToPath } from "node:url";
import { UdmfMap, wad, mapLumps } from "../src/udmf.mjs";
import { acsScripts, AcsScript, PCD, SCRIPT } from "../src/acs.mjs";
import { THING } from "../src/doomnums.mjs";
import { runScenarioIfMain, compareEachLaunch } from "../src/template.mjs";
import { runUzdoom } from "../src/uzdoom.mjs";
import * as cap from "../src/capture.mjs";

const SPEED = 64;
// [Doruk-Aksoy] Freedoom's SPCDOOR1, an animated door by this wad's ANIMDEFS, opening and closing through SPCDOOR2 to 4.
const ANIMATED_DOOR = "SPCDOOR1";
export const ANIMDEFS = `animateddoor ${ANIMATED_DOOR}\n  pic SPCDOOR2\n  pic SPCDOOR3\n  pic SPCDOOR4\n`;
// [Doruk-Aksoy] A pillar a mover crushes but does not kill in the time: shootable, so it does not fit, its health showing the crush's damage.
export const PROBE = { ednum: 20502, height: 128, health: 1000, tid: 60 };
export const DECORATE = `actor ZxCrushProbe ${PROBE.ednum}
{
  Radius 16
  Height ${PROBE.height}
  Health ${PROBE.health}
  +SOLID
  +SHOOTABLE
  +NOBLOOD
  States
  {
  Spawn:
    COL1 A -1
    Stop
  }
}
`;
// [Doruk-Aksoy] Each case: the special and its arguments after the tag, and the tagged sector's floor, ceiling and floor flat to start with;
// steps makes a stair of that many sectors in a row, start a mover the special stops, thing a solid thing standing in the sector.
export const CASES = [
  { name: "Floor_LowerToHighestEE", special: 256, args: [SPEED, 0], floor: 96, ceil: 224 },
  { name: "Floor_RaiseToLowest", special: 257, args: [0, 0], floor: -64, ceil: 128 },
  { name: "Floor_LowerToLowestCeiling", special: 258, args: [SPEED, 0, 0, 0], floor: 288, ceil: 400 },
  { name: "Floor_RaiseToCeiling", special: 259, args: [SPEED, 0, 0, 16], floor: 0, ceil: 128 },
  { name: "Floor_ToCeilingInstant", special: 260, args: [0, 0, 24], floor: 0, ceil: 128 },
  { name: "Floor_LowerByTexture", special: 261, args: [SPEED, 0], floor: 96, ceil: 224 },
  { name: "Ceiling_RaiseToHighest", special: 262, args: [SPEED, 0], floor: 0, ceil: 160 },
  { name: "Ceiling_ToHighestInstant", special: 263, args: [0, 0], floor: 0, ceil: 320 },
  { name: "Ceiling_LowerToNearest", special: 264, args: [SPEED, 0, 0], floor: 0, ceil: 320 },
  { name: "Ceiling_RaiseToLowest", special: 265, args: [SPEED, 0], floor: 0, ceil: 160 },
  { name: "Ceiling_RaiseToHighestFloor", special: 266, args: [SPEED, 0], floor: -128, ceil: -64 },
  { name: "Ceiling_ToFloorInstant", special: 267, args: [0, 0, 32], floor: 0, ceil: 16 },
  { name: "Ceiling_RaiseByTexture", special: 268, args: [SPEED, 0], floor: 0, ceil: 160 },
  { name: "Ceiling_LowerByTexture", special: 269, args: [SPEED, 0, 0], floor: 0, ceil: 320 },
  { name: "Stairs_BuildDownDoom", special: 270, args: [SPEED, 16, 0, 0], floor: 0, ceil: 128, flat: "FLAT14" },
  // [Doruk-Aksoy] Generic_Floor (tag, speed, height, target 5 the ceiling, flags 8 up): the height is the gap it stops short by.
  { name: "Generic_Floor to the ceiling, gap 20", special: 200, args: [SPEED, 20, 5, 8], floor: 0, ceil: 128 },
  // [Doruk-Aksoy] Tier 2: sync stairs read mid-climb at an eighth of a unit a tic, each later step faster by its rise.
  { name: "Stairs_BuildUpDoomSync", special: 271, args: [1, 16, 0], floor: 0, ceil: 128, flat: "FLAT14", steps: 3 },
  { name: "Stairs_BuildDownDoomSync", special: 272, args: [1, 16, 0], floor: 64, ceil: 192, flat: "FLAT14", steps: 3 },
  { name: "Stairs_BuildUpDoomCrush", special: 273, args: [SPEED, 16, 0, 0], floor: 0, ceil: 128, flat: "FLAT14", steps: 3 },
  { name: "Floor_Stop on a floor", special: 275, args: [], start: { special: 20, args: [8, 128] }, floor: 0, ceil: 256 },
  { name: "Floor_Stop on a platform", special: 275, args: [], start: { special: 63, args: [8, 0, 16] }, floor: 0, ceil: 256 },
  { name: "Ceiling_Stop on a ceiling", special: 276, args: [], start: { special: 40, args: [8, 128] }, floor: 0, ceil: 256 },
  { name: "Ceiling_Stop on a door", special: 276, args: [], start: { special: 10, args: [8, 0] }, floor: 0, ceil: 128 },
  { name: "Floor_CrushStop on a crushing floor", special: 46, args: [], start: { special: 28, args: [8, 10, 0] }, floor: 0, ceil: 128 },
  { name: "Floor_MoveToValueAndCrush up", special: 279, args: [SPEED, 48, 10, 0], floor: 0, ceil: 128 },
  { name: "Floor_MoveToValueAndCrush down", special: 279, args: [SPEED, -32, 0, 0], floor: 0, ceil: 128 },
  { name: "Ceiling_MoveToValueAndCrush", special: 280, args: [SPEED, 96, 10, 0], floor: 0, ceil: 256 },
  { name: "Generic_CrusherDist, fast", special: 284, args: [64, 64, 0, 10], floor: 0, ceil: 128, cycles: true },
  // [Doruk-Aksoy] Both speeds 24 or under: slowdown, the ceiling crawling once it presses the pillar.
  // [Doruk-Aksoy] Stopped between units, its clients take Ceiling_CrushStop's legacy plane, a whole unit until movers ride records (fua_snap_nolegacy 3).
  { name: "Generic_CrusherDist, slow, on a pillar", special: 284, args: [16, 16, 0, 10], floor: 0, ceil: 160, thing: PROBE.ednum, cycles: true, clientsWhole: true },
  // [Doruk-Aksoy] Doom's crush moves on through the pillar where no crush stops at it; Generic_Floor's crush flag (16) reaches every target.
  { name: "Generic_Floor to the ceiling crushing a pillar", special: 200, args: [SPEED, 0, 5, 24], floor: 0, ceil: 160, thing: PROBE.ednum, thingTid: PROBE.tid },
  { name: "Floor_MoveToValueAndCrush crushing a pillar, Doom's way", special: 279, args: [8, 150, 10, 1], floor: 0, ceil: 160, thing: PROBE.ednum },
  // [Doruk-Aksoy] Tier 3: a closed door raising after a wait of 70 tics (then waiting open past a netgame's checks), an open one closing after 70, read while each moves.
  { name: "Door_WaitRaise", special: 105, args: [16, 2000, 70, 0], floor: 0, ceil: 0 },
  { name: "Door_WaitClose", special: 106, args: [16, 70, 0], floor: 0, ceil: 128 },
  // [Doruk-Aksoy] Door_Animated opens the door to wait 200 tics; Door_AnimatedClose 35 tics in closes it (the door's top texture is ANIMDEFS' door).
  { name: "Door_AnimatedClose on an open door", special: 274, args: [1], start: { special: 14, args: [1, 200, 0] }, floor: 0, ceil: 0, top: ANIMATED_DOOR },
  // [Doruk-Aksoy] uzdoom@4f02fc2837: Doom's crush keeps a last step that lands on its destination through the pillar, where the build before stopped a step short.
  { name: "Floor_MoveToValueAndCrush to 96 through a pillar", special: 279, args: [SPEED, 96, 10, 1], floor: 0, ceil: 160, thing: PROBE.ednum },
  // [Doruk-Aksoy] uzdoom@4f02fc2837: a Doom crusher goes on when its linked sector's ceiling meets that sector's higher floor, where the build before stopped it there.
  { name: "Ceiling_LowerAndCrush past its linked sector's floor", special: 43, args: [16, 10, 1], floor: 0, ceil: 160, linkedFloor: 48 },
  // [Doruk-Aksoy] UZDoom's Generic_Crusher slows with both speeds 24 or under, where Zandronum slowed only one unit both ways.
  { name: "Generic_Crusher 16/16 on a pillar", special: 205, args: [16, 16, 0, 10], floor: 0, ceil: 160, thing: PROBE.ednum, cycles: true, clientsWhole: true },
  // [Doruk-Aksoy] The mover sweep: Eternity's gap arguments, UZDoom's crusher bottom, Generic_Floor's height under the ceiling, a move past 32768 units and a floor tied to its own ceiling.
  { name: "Ceiling_LowerToFloor, gap 24", special: 254, args: [SPEED, 0, 0, 24], floor: 0, ceil: 160 },
  { name: "Ceiling_LowerToHighestFloor, gap 16", special: 192, args: [SPEED, 0, 0, 16], floor: 0, ceil: 160 },
  { name: "Ceiling_CrushAndRaise stopping 8 above the floor", special: 42, args: [8, 10, 0], floor: 0, ceil: 64, cycles: true, clientsWhole: true },
  { name: "Generic_Floor to the lowest ceiling, 24 under", special: 200, args: [SPEED, 24, 4, 8], floor: 0, ceil: 128 },
  // [Doruk-Aksoy] Past 32768 units the legacy mover commands' 32-bit heights wrap on clients, so a netgame holds only the server to it until movers ride records (fua_snap_nolegacy 3).
  { name: "Ceiling_MoveToValue to 40000, up", special: 47, args: [SPEED, 40000, 0, 0], floor: 0, ceil: 256, localOnly: true },
  { name: "Floor_RaiseByValue with its floor linked to its own ceiling", special: 23, args: [SPEED, 32], floor: 0, ceil: 128, selfLink: true },
  // [Doruk-Aksoy] uzdoom@7104b01193: Plat_Stop's remove frees the floor for a later raise; remove sits in arg1, which ours reads, and in arg3, which UZDoom reads.
  { name: "Plat_Stop removing a lift, then a raise", special: 61, args: [2, 0, 2], start: { special: 60, args: [16, 35] }, after: { special: 23, args: [SPEED, 64] },
    floor: 0, ceil: 256 },
];
// [Doruk-Aksoy] The tag of a case's linked sector, which an OPEN script ties to its ceiling by Sector_SetLink.
export const LINKED_TAG = (i) => 1000 + i;
const SECTOR_SETLINK = 51;
const LINK_CEILING = 2;
// [Doruk-Aksoy] Each sector read back, a case's steps in a row; read k is tagged k + 1 and is the map's sector k + 1, the room being sector 0.
export const READS = CASES.flatMap((c, i) => Array.from({ length: c.steps || 1 }, (_, step) => ({ c, i, step })));
// [Doruk-Aksoy] A case's first sector's tag.
export const TAG = (i) => READS.findIndex((r) => r.i === i) + 1;
export const BARREL_TID = 50;
export const STOPPER_TID = 51;
// [Doruk-Aksoy] A third barrel, a case's `after` special, run AFTER_STOP tics after the stoppers.
export const AFTER_TID = 52;
const STOP_AFTER = 35;
const AFTER_STOP = 10;
const RADIUS = { x0: 0, y0: 0, x1: 128 * CASES.length + 128, y1: 1000 };
// [Doruk-Aksoy] How a read is named in a fault.
export const LABEL = (r) => `${r.c.name} (${r.c.special})${r.c.steps ? ` step ${r.step + 1}` : ""}`;
export const STRINGS = ["heights", " ", " health "];

// [Doruk-Aksoy] A room with each case's sectors in a row, edges textured for the by-texture specials, a barrel carrying its special and one its start.
export function buildSpecialsMap() {
  const m = new UdmfMap();
  const room = m.room(RADIUS.x0, RADIUS.y0, RADIUS.x1, RADIUS.y1, { heightfloor: 0, heightceiling: 256, texturefloor: "FLOOR4_8", textureceiling: "CEIL3_5", lightlevel: 192 },
    () => ({ side: { texturemiddle: "STARTAN2" } }));
  const edge = { texturetop: "STARTAN2", texturebottom: "STARTAN2" };
  const barrel = (x, y, tid, special, args) => {
    const a = [...args, 0, 0, 0, 0, 0].slice(0, 5);
    m.thing({ x, y, angle: 0, type: THING.ExplosiveBarrel, id: tid, special, arg0: a[0], arg1: a[1], arg2: a[2], arg3: a[3], arg4: a[4] });
  };
  CASES.forEach((c, i) => {
    const x = 96 + i * 128, n = c.steps || 1, w = 96 / n;
    const props = { heightfloor: c.floor, heightceiling: c.ceil, texturefloor: c.flat || "FLOOR4_8", textureceiling: "CEIL3_5", lightlevel: 192 };
    const steps = Array.from({ length: n }, (_, k) => m.sector({ ...props, id: TAG(i) + k }));
    // [Doruk-Aksoy] Each step's lines face it, the next step behind its east edge, so a stair finds them in order.
    const inner = c.top ? { ...edge, texturetop: c.top } : edge;
    steps.forEach((s, k) => {
      const xa = x + k * w, xb = xa + w;
      if (k === 0) m.opening(xa, 200, xa, 296, s, room, inner, edge);
      m.opening(xa, 296, xb, 296, s, room, inner, edge);
      m.opening(xb, 296, xb, 200, s, k + 1 < n ? steps[k + 1] : room, inner, edge);
      m.opening(xb, 200, xa, 200, s, room, inner, edge);
    });
    if (c.thing) m.thing({ x: x + 48, y: 248, angle: 0, type: c.thing, id: c.thingTid || 0 });
    if (c.start) {
      barrel(x + 48, 480, BARREL_TID, c.start.special, [TAG(i), ...c.start.args]);
      barrel(x + 48, 900, STOPPER_TID, c.special, [TAG(i), ...c.args]);
      // [Doruk-Aksoy] Out of the other barrels' blast radius, so it dies only when the script damages it.
      if (c.after) barrel(x + 48, 690, AFTER_TID, c.after.special, [TAG(i), ...c.after.args]);
    } else barrel(x + 48, 480, BARREL_TID, c.special, [TAG(i), ...c.args]);
  });
  // [Doruk-Aksoy] Each linked case's other sector, apart between the barrels, its floor the case's own; made after every case's, so read k stays sector k + 1.
  CASES.forEach((c, i) => {
    if (c.linkedFloor === undefined) return;
    const x = 96 + i * 128;
    const linked = m.sector({ heightfloor: c.linkedFloor, heightceiling: c.ceil, texturefloor: "FLOOR4_8", textureceiling: "CEIL3_5", lightlevel: 192, id: LINKED_TAG(i) });
    m.opening(x, 600, x, 696, linked, room, edge, edge);
    m.opening(x, 696, x + 96, 696, linked, room, edge, edge);
    m.opening(x + 96, 696, x + 96, 600, linked, room, edge, edge);
    m.opening(x + 96, 600, x, 600, linked, room, edge, edge);
  });
  m.thing({ x: 48, y: 96, angle: 90, type: 1 });
  return m;
}

// [Doruk-Aksoy] Script 1: on a tic a crush damages (a fourth one), Thing_Damage (119) on the barrels, which runs each one's special as it dies,
// then on the stoppers; once every mover stopped, each sector's heights and the crushed probe's health.
const THING_DAMAGE = 119;
const APROP_HEALTH = 0;
export function buildScript() {
  const damage = (tid) => [PCD.PUSHNUMBER, tid, PCD.PUSHNUMBER, 1000, PCD.PUSHNUMBER, 0, PCD.LSPEC1 + 2, THING_DAMAGE];
  const s = new AcsScript().label("align").emit(PCD.TIMER, PCD.PUSHNUMBER, 4, PCD.MODULUS).jump(PCD.IFNOTGOTO, "go")
    .emit(PCD.DELAYDIRECT, 1).jump(PCD.GOTO, "align").label("go");
  return s.emit(...damage(BARREL_TID), PCD.DELAYDIRECT, STOP_AFTER, ...damage(STOPPER_TID), PCD.DELAYDIRECT, AFTER_STOP, ...damage(AFTER_TID), PCD.DELAYDIRECT, 105 - STOP_AFTER - AFTER_STOP,
    PCD.BEGINPRINT, PCD.PUSHNUMBER, 0, PCD.PRINTSTRING,
    ...READS.flatMap((_, k) => [PCD.GETSECTORFLOORZ, PCD.GETSECTORCEILINGZ].flatMap((op) => [PCD.PUSHNUMBER, 1, PCD.PRINTSTRING,
      PCD.PUSHNUMBER, k + 1, PCD.PUSHNUMBER, 0, PCD.PUSHNUMBER, 0, op, PCD.PRINTNUMBER])),
    PCD.PUSHNUMBER, 2, PCD.PRINTSTRING, PCD.PUSHNUMBER, PROBE.tid, PCD.PUSHNUMBER, APROP_HEALTH, PCD.GETACTORPROPERTY, PCD.PRINTNUMBER,
    PCD.ENDLOG, PCD.TERMINATE).words();
}

// [Doruk-Aksoy] Script 2: Ceiling_CrushStop (44) on each crusher that never stops by itself, so a netgame's sectors come to rest.
const CEILING_CRUSHSTOP = 44;
export function buildFreezeScript() {
  return [...CASES.flatMap((c, i) => c.cycles ? [PCD.PUSHNUMBER, TAG(i), PCD.LSPEC1, CEILING_CRUSHSTOP] : []), PCD.TERMINATE];
}

// [Doruk-Aksoy] Script 3, OPEN: Sector_SetLink ties each linked sector's ceiling to its case's, and a self-linked case's ceiling to its own floor.
export function buildLinkScript() {
  const link = (control, tag, ceiling) => [PCD.PUSHNUMBER, control, PCD.PUSHNUMBER, tag, PCD.PUSHNUMBER, ceiling, PCD.PUSHNUMBER, LINK_CEILING, PCD.LSPEC1 + 3, SECTOR_SETLINK];
  // [Doruk-Aksoy] A linked case's other sector follows its ceiling; a self-linked case's own ceiling follows its floor.
  return [...CASES.flatMap((c, i) => c.linkedFloor !== undefined ? link(TAG(i), LINKED_TAG(i), 1) : c.selfLink ? link(TAG(i), TAG(i), 0) : []), PCD.TERMINATE];
}

// [Doruk-Aksoy] The probe's DECORATE and `map`, script 1 its behavior, script 3 its links, and script 2 too where `freeze` asks.
export function specialsWad(map, { freeze = false } = {}) {
  const scripts = [{ code: buildScript(), type: SCRIPT.CLOSED, number: 1 }, { code: buildLinkScript(), type: SCRIPT.OPEN, number: 3 },
    ...(freeze ? [{ code: buildFreezeScript(), type: SCRIPT.CLOSED, number: 2 }] : [])];
  return wad([{ name: "DECORATE", data: Buffer.from(DECORATE, "latin1") }, { name: "ANIMDEFS", data: Buffer.from(ANIMDEFS, "latin1") },
    ...mapLumps("MAP01", map, { behavior: acsScripts(scripts, STRINGS) })]);
}

export function buildSpecialsWad() {
  return specialsWad(buildSpecialsMap());
}

// [Doruk-Aksoy] Script 1's heights, [floor, ceiling] a read in map units, or null.
export function parseHeights(log) {
  const m = /heights((?: -?\d+){2,})/.exec(String(log));
  if (!m) return null;
  const n = m[1].trim().split(" ").map((v) => Number(v) / 65536);
  return READS.map((_, k) => [n[2 * k], n[2 * k + 1]]);
}

// [Doruk-Aksoy] Where UZDoom's GL leaves each read's sector, [floor, ceiling] (`--uzdoom`, 2026-11-30; the last ten 2026-12-01).
export const UZDOOM_HEIGHTS = [[0, 224], [-64, 128], [256, 400], [112, 128], [104, 128], [-32, 224], [0, 256], [0, 256], [0, 256],
  [0, 256], [-128, 0], [0, 32], [0, 288], [0, 192], [-16, 128], [108, 128], [13.25, 128], [26.5, 128], [39.75, 128], [50.75, 192],
  [37.5, 192], [24.25, 192], [16, 128], [32, 128], [48, 128], [-36, 256], [-36, 256], [0, 220], [0, 92], [36, 128], [48, 128], [-32, 128],
  [0, 96], [0, 16], [0, 114.875], [32, 160], [106, 160], [0, 72], [0, 56], [0, 0], [96, 160], [0, 8], [0, 114.875], [0, 24], [0, 16], [0, 33], [104, 128], [0, 1104], [32, 160], [64, 256]];
// [Doruk-Aksoy] The crushed Generic_Floor probe's health in UZDoom (`--uzdoom`, 2026-11-30): twenty a fourth tic, Hexen's crush holding it.
export const UZDOOM_HEALTH = 480;

// [Doruk-Aksoy] The crushed Generic_Floor probe's health from script 1, or null.
export function parseHealth(log) {
  const m = /health (-?\d+)/.exec(String(log));
  return m ? Number(m[1]) : null;
}

export function judgeHealth(got, want = UZDOOM_HEALTH) {
  return got === want ? [] : [`the pillar Generic_Floor crushed has ${got === null ? "no" : got} health, not UZDoom's ${want}`];
}

export function judgeHeights(got, want = UZDOOM_HEIGHTS) {
  if (!got) return ["script 1 logged no heights"];
  if (!want) return ["no UZDoom reference heights recorded"];
  return READS.flatMap((r, k) => (got[k][0] === want[k][0] && got[k][1] === want[k][1]) ? []
    : [`${LABEL(r)} left floor ${got[k][0]} ceiling ${got[k][1]}, not UZDoom's ${want[k][0]} ${want[k][1]}`]);
}

export async function judgeLaunch(c, inst, label) {
  await cap.waitTics(c, 10);
  const log = await cap.exec(c, "puke 1", { quietMs: 4500 });
  const faults = [...judgeHeights(parseHeights(log)), ...judgeHealth(parseHealth(log))];
  return { line: faults.length ? `FAIL ${label}: ${faults.join("; ")}` : `PASS ${label}: ${CASES.length} specials leave their sectors where UZDoom's do, the gap, crushes and stops included`, failed: faults.length ? 1 : 0 };
}

export const SIDES = [{ name: "vk" }];

export const UZDOOM_CHAIN = "wait 35;puke 1;wait 140;quit";

if (process.argv.includes("--uzdoom") && process.argv[1] && path.resolve(process.argv[1]) === fileURLToPath(import.meta.url)) {
  const dir = fs.mkdtempSync(path.join(os.tmpdir(), "linespecials-uzdoom-"));
  const file = path.join(dir, "linespecials.wad");
  fs.writeFileSync(file, buildSpecialsWad());
  const log = runUzdoom({ pk3: file, map: "MAP01", chain: UZDOOM_CHAIN, dir, backend: "gl" });
  const heights = parseHeights(log);
  console.log(`UZDoom: ${JSON.stringify(heights)} health ${parseHealth(log)} (${dir})`);
  process.exit(heights ? 0 : 1);
} else {
  runScenarioIfMain(import.meta.url, () => ({ name: "linespecials", wad: buildSpecialsWad(), maps: ["MAP01"], sides: SIDES, judgeLaunch }), compareEachLaunch);
}
