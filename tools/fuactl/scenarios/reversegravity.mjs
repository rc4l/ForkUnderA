// [MGOOOOOO] Reverse gravity (features/reverse-gravity) on a player: two courses stepped tic by tic upright and again reversed on their mirror (a step, ice, a drop, a low ceiling, a slope, a jump, a crouch; a solid actor, a 3D floor's underside, teleports, a spring pad, falls that hurt and one that does not): exit 0 when every tic's x, y, speeds and health match and its z, vertical speed and eye mirror, the flip survives a savegame and a morph, steps on its ceiling's flat, finds a secret its floor's damage spares, and turns back.
//
// usage:  node scenarios/reversegravity.mjs [port]
import { UdmfMap, wad, mapLumps, pk3 } from "../src/udmf.mjs";
import { SPECIAL, THING } from "../src/doomnums.mjs";
import { PCD, acsScripts, callSpecial } from "../src/acs.mjs";
import { runScenarioIfMain, compareEachLaunch, MUTE } from "../src/template.mjs";
import { stepPausedTics } from "../src/shot.mjs";
import { dmxSound } from "./mbfdehsounds.mjs";
import { stepSounds } from "./decoratefootsteps.mjs";
import * as cap from "../src/capture.mjs";
import { ensureCheat, CHEATS } from "../src/play.mjs";
import fs from "node:fs";
import os from "node:os";
import path from "node:path";

// [MGOOOOOO] The height the course is mirrored about, 0 so a sloped plane's mirror keeps its d and rounds as its original does: a plane at h on MAP01 is at MIRROR - h on MAP02.
export const MIRROR = 0;
const Y0 = 448;
const Y1 = 576;
const START = { x: 64, y: 512 };
const ICE = "FLAT19";
const WALL = { texturemiddle: "STARTAN2" };
const STEP = { texturetop: "STARTAN2", texturebottom: "STEP1" };

// [MGOOOOOO] MAP01's corridor west to east: each segment's east edge, floor, ceiling, and whether its floor is ice; slope tilts F's floor down to G's at their edge.
export const SEGMENTS = [
  { name: "A", x1: 512, floor: 0, ceiling: 256 },
  { name: "B step", x1: 768, floor: 24, ceiling: 256 },
  { name: "C ice", x1: 1280, floor: 24, ceiling: 256, ice: true },
  { name: "D drop", x1: 1792, floor: -72, ceiling: 256 },
  { name: "E low", x1: 2048, floor: -48, ceiling: 32 },
  { name: "F slope", x1: 2560, floor: -48, ceiling: 256, slope: true },
  { name: "G", x1: 3328, floor: -112, ceiling: 256 },
];

// [MGOOOOOO] MAP03's corridor: a solid actor stepped onto, an icy 3D floor (its underside on the mirror), a teleport, a spring pad left through a teleport keeping height, a fall that hurts and one into a sector that spares it.
export const SEGMENTS2 = [
  { name: "A", x1: 384, floor: 0, ceiling: 192 },
  { name: "B bridge", x1: 896, floor: 0, ceiling: 192, bridge: { x: 640 } },
  { name: "C icy 3D floor", x1: 1408, floor: 0, ceiling: 192, slab3d: { height: 24, tag: 10, ice: true }, teleport: { tid: 1, x: 1664 } },
  { name: "D arrival", x1: 2048, floor: -40, ceiling: 256 },
  { name: "E spring", x1: 2560, floor: -104, ceiling: 256, spring: true, teleport: { tid: 2, x: 2816, keepHeight: true } },
  { name: "F arrival", x1: 3072, floor: -88, ceiling: 256 },
  { name: "G fall", x1: 4096, floor: -744, ceiling: 256 },
  { name: "H soft fall", x1: 5120, floor: -1384, ceiling: 256, nofall: true },
];

// [MGOOOOOO] The bridge actor's size, and the editor numbers of it upright and hung from the ceiling.
export const BRIDGE = { radius: 64, height: 24, ednum: 20291, hungEdnum: 20292 };
// [MGOOOOOO] MAPINFO common.txt's DoomEdNums number, which the DECORATE check in doomnums.test.mjs cannot read.
const TELEPORT_DEST = 14;

// [MGOOOOOO] A closed room off the corridor that hurts on its floor and holds a secret, reached by script 3's teleport.
export const ROOM = { x0: 0, y0: 0, x1: 256, y1: 256, height: 256, tid: 50, damage: 10, interval: 16 };
// [MGOOOOOO] The scripts: 2 logs the secrets found after SECRETS_MARK, 3 teleports its activator into the room.
export const SECRETS_MARK = "zxsecrets ";
const LEVELINFO_FOUND_SECRETS = 4;
// [MGOOOOOO] The generalized sector special's secret bit (SECRET_MASK), which a UDMF sector's special carries.
const SECRET_SPECIAL = 1024;

// [MGOOOOOO] A segment turned top to bottom: its floor where the ceiling was and the reverse, its flats swapped.
export function mirrorSegment(s) {
  return { ...s, floor: MIRROR - s.ceiling, ceiling: MIRROR - s.floor, mirrored: true };
}

// [MGOOOOOO] The sector's own planes and flats, tagged for its 3D floor and spared falling damage where the segment says.
export function segmentSector(s) {
  const iceFlat = s.ice ? ICE : null;
  return {
    heightfloor: s.floor,
    heightceiling: s.ceiling,
    texturefloor: s.mirrored ? "CEIL3_5" : iceFlat || "FLOOR4_8",
    textureceiling: s.mirrored ? iceFlat || "FLOOR4_8" : "CEIL3_5",
    lightlevel: 192,
    ...(s.slab3d ? { id: s.slab3d.tag } : {}),
    ...(s.nofall ? { nofallingdamage: true } : {}),
  };
}

// [MGOOOOOO] A slab3d segment's control sector, a 3D floor on both maps because a real floor grips from the tic a step begins and a 3D floor's top from the tic after, its floor's flat the grip of its top (as secfriction reads it) and its underside.
export function slabControl(s) {
  const { height, ice } = s.slab3d;
  const lo = s.mirrored ? s.ceiling - height : s.floor;
  return { heightfloor: lo, heightceiling: lo + height, texturefloor: ice ? ICE : "FLOOR4_8", textureceiling: "FLOOR4_8", lightlevel: 192 };
}

// [MGOOOOOO] The corridor of segments, each its own sector joined to the next by a two-sided line, the player starting in the first facing east; `room` adds the hazard room.
export function buildCourse(segments, { room = false } = {}) {
  const m = new UdmfMap();
  const mirrored = segments.some((s) => s.mirrored);
  let x0 = 0;
  const sectors = segments.map((s) => {
    const at = { sec: m.sector(segmentSector(s)), x0, x1: s.x1, seg: s };
    x0 = s.x1;
    return at;
  });
  sectors.forEach(({ sec, x0: a, x1: b, seg }, i) => {
    m.wall(a, Y1, b, Y1, sec, WALL);
    m.wall(b, Y0, a, Y0, sec, WALL);
    if (i === 0) m.wall(a, Y0, a, Y1, sec, WALL);
    if (seg.bridge) m.thing({ x: seg.bridge.x, y: START.y, angle: 0, type: seg.mirrored ? BRIDGE.hungEdnum : BRIDGE.ednum });
    if (seg.spring) m.thing({ x: (a + b) / 2, y: START.y + 40, angle: 0, type: THING.SpringPadZone });
    if (seg.slab3d) {
      // [MGOOOOOO] The slab's control sector, sealed away north.
      const cx = 64 * i, cy = 1024;
      m.room(cx, cy, cx + 64, cy + 64, slabControl(seg),
        (edge) => ({ side: WALL, line: edge === "west" ? { special: SPECIAL.Sector_Set3DFloor, arg0: seg.slab3d.tag, arg1: 1, arg2: 0, arg3: 255 } : {} }));
    }
    if (seg.teleport) m.thing({ x: seg.teleport.x, y: START.y, angle: 0, type: TELEPORT_DEST, id: seg.teleport.tid });
    if (i === sectors.length - 1) { m.wall(b, Y1, b, Y0, sec, WALL); return; }
    // [MGOOOOOO] Running south, so the west segment is the line's front; a slope's Plane_Align tilts the front's floor (or a mirror's ceiling) to the next, a teleport sends whoever crosses it east to its spot.
    const slope = seg.slope ? { special: SPECIAL.Plane_Align, ...(seg.mirrored ? { arg1: 1 } : { arg0: 1 }) } : {};
    const teleport = seg.teleport ? { special: SPECIAL.Teleport_NoFog, arg0: seg.teleport.tid, arg1: 1, arg3: seg.teleport.keepHeight ? 1 : 0, playercross: true, repeatspecial: true } : {};
    m.opening(b, Y1, b, Y0, sec, sectors[i + 1].sec, STEP, STEP, { ...slope, ...teleport });
  });
  if (room) {
    const floor = mirrored ? MIRROR - ROOM.height : 0;
    m.room(ROOM.x0, ROOM.y0, ROOM.x1, ROOM.y1, { heightfloor: floor, heightceiling: floor + ROOM.height, texturefloor: "FLOOR4_8", textureceiling: "CEIL3_5", lightlevel: 192,
      special: SECRET_SPECIAL, damageamount: ROOM.damage, damageinterval: ROOM.interval }, () => ({ side: WALL }));
    m.thing({ x: (ROOM.x0 + ROOM.x1) / 2, y: (ROOM.y0 + ROOM.y1) / 2, angle: 0, type: TELEPORT_DEST, id: ROOM.tid });
  }
  m.thing({ x: START.x, y: START.y, angle: 0, type: 1 });
  return m;
}

// [MGOOOOOO] The room's scripts, closed for a puke: 2 logs the secrets found, 3 teleports the player into the room.
export function roomScripts() {
  const logSecrets = [PCD.BEGINPRINT, PCD.PUSHNUMBER, 0, PCD.PRINTSTRING, PCD.PUSHNUMBER, LEVELINFO_FOUND_SECRETS, PCD.GETLEVELINFO, PCD.PRINTNUMBER, PCD.ENDLOG, PCD.TERMINATE];
  const toRoom = [...callSpecial(SPECIAL.Teleport_NoFog, [ROOM.tid, 1, 0, 0]), PCD.TERMINATE];
  return acsScripts([{ code: logSecrets, number: 2, open: false }, { code: toRoom, number: 3, open: false }], [SECRETS_MARK]);
}

// [MGOOOOOO] Each map: MAP01's course upright and MAP02's mirrored for the reversed run, then MAP03 and MAP04 the same for the second course and its room.
export const MAPS = {
  MAP01: { title: "Upright", segments: SEGMENTS },
  MAP02: { title: "Reversed", segments: SEGMENTS.map(mirrorSegment) },
  MAP03: { title: "Upright, second course", segments: SEGMENTS2, room: true },
  MAP04: { title: "Reversed, second course", segments: SEGMENTS2.map(mirrorSegment), room: true },
};

const DECORATE = `
Actor ZXGravityStepper : DoomPlayer
{
  +PLAYERPAWN.MAKEFOOTSTEPS
}

Actor ZXBridge ${BRIDGE.ednum}
{
  Radius ${BRIDGE.radius}
  Height ${BRIDGE.height}
  +SOLID
  +NOGRAVITY
  States
  {
  Spawn:
    TNT1 A -1
    Stop
  }
}

Actor ZXBridgeHung : ZXBridge ${BRIDGE.hungEdnum}
{
  +SPAWNCEILING
}

Actor ZXFlipGravity : CustomInventory
{
  States
  {
  Pickup:
    TNT1 A 0 A_ChangeFlag("REVERSEGRAVITY", true)
    Stop
  }
}

Actor ZXUnflipGravity : CustomInventory
{
  States
  {
  Pickup:
    TNT1 A 0 A_ChangeFlag("REVERSEGRAVITY", false)
    Stop
  }
}
`;

// [MGOOOOOO] The step a walk on the plain flat plays, upright on MAP01's floors and reversed on MAP02's ceilings.
export const STEP_SOUND = "zx/steprg";
const STEP_LUMP = "DSZXRG";

// [MGOOOOOO] The ice flat's grip, slippery, so a reversed player gripping by its floor's flat instead would slide another way; the plain flat steps.
const TERRAIN = `terrain ZXIce\n{\n  friction 1.6\n}\n\nfloor ${ICE} ZXIce\n\n` +
  `terrain ZXSteps\n{\n  stepsounds ${STEP_SOUND}\n  stepvolume 1.0\n  walksteptics 10\n  runsteptics 5\n}\n\nfloor FLOOR4_8 ZXSteps\n`;

export function buildReverseGravityPk3() {
  return pk3([
    ...Object.entries(MAPS).map(([map, { segments, room }]) => ({ name: `maps/${map}.wad`, data: wad(mapLumps(map, buildCourse(segments, { room }), room ? { behavior: roomScripts() } : {})) })),
    { name: "decorate.txt", data: DECORATE },
    { name: "terrain.txt", data: TERRAIN },
    { name: "mapinfo.txt", data: `gameinfo\n{\n  playerclasses = "ZXGravityStepper"\n}\n` + Object.entries(MAPS).map(([map, { title }]) => `map ${map} "${title}"\n{\n}\n`).join("") },
    { name: "sndinfo.txt", data: `${STEP_SOUND} ${STEP_LUMP}\n$limit ${STEP_SOUND} 0\n` },
    { name: `sounds/${STEP_LUMP.toLowerCase()}.lmp`, data: dmxSound(11025) },
  ]);
}

// [MGOOOOOO] The input stream by tic: console lines run before that tic is stepped.
export const INPUT = [
  { at: 0, lines: ["+forward"] },
  { at: 12, lines: ["+jump"] },
  { at: 14, lines: ["-jump"] },
  { at: 36, lines: ["+crouch"] },
  { at: 52, lines: ["-crouch"] },
  { at: 112, lines: ["+jump"] },
  { at: 114, lines: ["-jump"] },
  { at: 165, lines: ["-forward"] },
];
export const TRACE_TICS = 230;
// [MGOOOOOO] The second course is run held forward to its east wall.
export const INPUT2 = [{ at: 0, lines: ["+forward"] }];
export const TRACE2_TICS = 420;
const RELEASE = ["-forward", "-jump", "-crouch"];
// [MGOOOOOO] Long enough for a changed button to reach the player's command while paused, which the paused game keeps building each tic.
const INPUT_SETTLE_MS = 150;
// [MGOOOOOO] How long a flipped player has to rise to the ceiling and stop squatting from the landing before the trace starts.
const SETTLE_TICS = 70;
// [MGOOOOOO] P_CalcHeight's bob angle turns FINEANGLES/20 a tic.
const BOB_CYCLE_TICS = 20;
// [MGOOOOOO] Positions come at a thousandth, so one rounding each side.
export const TOLERANCE = 0.0025;

const { sleep } = cap;

async function readRow(c) {
  const w = await c.rpc("world.actors", { players: true, all: true });
  const p = (w.actors || []).find((a) => a.player === 0);
  if (!p) throw new Error("world.actors listed no player 0");
  const cam = await c.rpc("player.camera", {});
  // [MGOOOOOO] eyez, not viewz, which is the last drawn frame's and reads a tic behind when no frame has drawn the step yet.
  return { x: p.x, y: p.y, z: p.z, vx: p.vx, vy: p.vy, vz: p.vz, hgt: p.hgt, angle: p.angle, health: p.health, cls: p.c, viewz: cam.eyez, floorz: cam.floorz, ceilingz: cam.ceilingz };
}

// [MGOOOOOO] The player's row after each tic of an input stream, stepped one tic at a time from a paused game.
async function trace(c, input = INPUT, tics = TRACE_TICS) {
  const rows = [];
  await c.rpc("sim.pause", {});
  try {
    let at = (await c.rpc("sim.tic", {})).leveltime;
    // [MGOOOOOO] The view bob's phase is the level's clock, so both runs start at the same point of its cycle.
    while (at % BOB_CYCLE_TICS) {
      await stepPausedTics(c, 1);
      at = (await c.rpc("sim.tic", {})).leveltime;
    }
    rows.push(await readRow(c));
    for (let t = 0; t < tics; t++) {
      const due = input.filter((s) => s.at === t).flatMap((s) => s.lines);
      for (const line of due) await cap.exec(c, line, { quietMs: 30 });
      if (due.length) await sleep(INPUT_SETTLE_MS);
      await stepPausedTics(c, 1);
      const now = (await c.rpc("sim.tic", {})).leveltime;
      if (now !== at + 1) throw new Error(`a step ran ${now - at} tics, not 1, at tic ${t}`);
      at = now;
      rows.push(await readRow(c));
    }
  } finally {
    for (const line of RELEASE) await cap.exec(c, line, { quietMs: 30 });
    await c.rpc("sim.resume", {}).catch(() => {});
  }
  return rows;
}

// [MGOOOOOO] Where a reversed row should be for an upright one: the same across, z, its vertical speed and its eye mirrored about MIRROR.
export function mirrorRow(r) {
  return { ...r, z: MIRROR - r.z - r.hgt, vz: -r.vz, viewz: MIRROR - r.viewz };
}

const FIELDS = ["x", "y", "z", "vx", "vy", "vz", "hgt", "angle", "health", "viewz"];

// [MGOOOOOO] Heights are given the gap between the upright floor's mirror and the reversed ceiling under the player, as a sloped ceiling's plane rounds apart from the floor plane it mirrors, up to PLANE_SLACK_MAX so a missed step is never forgiven.
const PLANE_SLACK = new Set(["z", "viewz"]);
export const PLANE_SLACK_MAX = 0.5;

// [MGOOOOOO] The first tic whose reversed row is not the upright row's mirror, with the fields that differ, or null when every tic mirrors.
export function firstMismatch(up, rev, tolerance = TOLERANCE) {
  if (up.length !== rev.length) return { tic: Math.min(up.length, rev.length), fields: ["length"], want: up.length, got: rev.length };
  for (let i = 0; i < up.length; i++) {
    const want = mirrorRow(up[i]);
    const slack = Math.min(PLANE_SLACK_MAX, Math.abs(MIRROR - up[i].floorz - rev[i].ceilingz));
    const fields = FIELDS.filter((f) => !(Math.abs(want[f] - rev[i][f]) <= tolerance + (PLANE_SLACK.has(f) ? slack : 0)));
    if (fields.length) return { tic: i, fields, want, got: rev[i] };
  }
  return null;
}

// [MGOOOOOO] The segments an upright run never entered.
function segmentGaps(segments, up) {
  let x0 = 0;
  return segments.flatMap((s) => {
    const lo = x0;
    x0 = s.x1;
    return up.some((r) => r.x >= lo && r.x < s.x1) ? [] : [`never entered ${s.name}`];
  });
}

const near = (a, b) => Math.abs(a - b) <= TOLERANCE;

// [MGOOOOOO] What the upright run must have met for the comparison to test it: each segment entered, the step, the drop, a jump, a crouch, the low ceiling bumped and the slope walked down.
export function courseGaps(up) {
  const gaps = segmentGaps(SEGMENTS, up);
  if (!up.some((r) => near(r.z, 24) && near(r.vz, 0))) gaps.push("never stood on the step");
  if (!up.some((r) => near(r.z, -72))) gaps.push("never landed in the drop");
  if (!up.some((r) => r.vz > 0)) gaps.push("never jumped");
  if (!up.some((r) => r.hgt < 56 - TOLERANCE)) gaps.push("never crouched");
  if (!up.some((r) => near(r.z + r.hgt, 32))) gaps.push("never bumped the low ceiling");
  if (!up.some((r) => r.x > 2048 && r.x < 2560 && r.z < -48 - 1 && near(r.z, r.floorz))) gaps.push("never walked down the slope");
  return gaps;
}

// [MGOOOOOO] What the upright run of the second course must have met: each segment, the bridge stood on, the icy 3D floor, two teleports with the second kept off the ground, a bounce on the spring pad, a fall that hurt and one that did not.
export function course2Gaps(up) {
  const gaps = segmentGaps(SEGMENTS2, up);
  const seg = (name) => {
    const i = SEGMENTS2.findIndex((s) => s.name === name);
    return { lo: i ? SEGMENTS2[i - 1].x1 : 0, hi: SEGMENTS2[i].x1, floor: SEGMENTS2[i].floor };
  };
  const inSeg = (r, s) => r.x >= s.lo && r.x < s.hi;
  const standsAt = (r, z) => near(r.z, z) && near(r.vz, 0);
  const b = SEGMENTS2.find((s) => s.bridge).bridge.x;
  if (!up.some((r) => Math.abs(r.x - b) < BRIDGE.radius && standsAt(r, BRIDGE.height))) gaps.push("never stood on the bridge");
  if (!up.some((r) => inSeg(r, seg("C icy 3D floor")) && standsAt(r, 24))) gaps.push("never stood on the icy 3D floor");
  const jumps = up.flatMap((r, i) => (i && Math.abs(r.x - up[i - 1].x) > 128 ? [i] : []));
  if (jumps.length !== 2) gaps.push(`teleported ${jumps.length} times, not 2`);
  else if (!(up[jumps[1]].z - up[jumps[1]].floorz > 1)) gaps.push("the second teleport kept no height");
  const spring = seg("E spring");
  if (!up.some((r, i) => i && inSeg(r, spring) && near(r.z, spring.floor) && up[i - 1].vz < 0 && r.vz > 0)) gaps.push("never bounced on the spring pad");
  const fall = seg("G fall"), soft = seg("H soft fall");
  const lastInFall = up.filter((r) => inSeg(r, fall)).at(-1);
  if (!lastInFall || !(lastInFall.health < 100)) gaps.push("the fall into G did no damage");
  if (!up.some((r) => inSeg(r, soft) && near(r.z, soft.floor))) gaps.push("never landed in H");
  else if (up.at(-1).health !== lastInFall?.health) gaps.push("the fall into H hurt");
  return gaps;
}

function rowText(r) {
  return FIELDS.map((f) => `${f} ${Number(r[f]).toFixed(3)}`).join(" ");
}

// [MGOOOOOO] The reversed player once still: resting with its top on the ceiling, not moving up or down.
function restsOnCeiling(r) {
  return Math.abs(r.z + r.hgt - r.ceilingz) <= TOLERANCE && Math.abs(r.vz) <= TOLERANCE;
}

const exec = (c, text) => cap.exec(c, text, { quietMs: 300 });

// [MGOOOOOO] How long the room's checks wait, enough for its floor to hurt several times.
const ROOM_TICS = 70;

async function enterMap(c, map) {
  await exec(c, `map ${map}`);
  await cap.waitInLevel(c, undefined, { pressThrough: true });
}

// [MGOOOOOO] God mode off, which the locked launch turns on, and Hexen's falling damage on, so a fall and a floor can hurt.
async function hurtable(c) {
  const god = await ensureCheat(c, CHEATS.find((ch) => ch.command === "god"), cap, false);
  if (god.on !== false) throw new Error("god mode never turned off");
  await exec(c, "sv_falldamage 1");
}

// [MGOOOOOO] The secrets found, out of script 2's log line.
export function foundSecrets(text) {
  const m = new RegExp(`${SECRETS_MARK}(\\d+)`).exec(String(text));
  return m ? Number(m[1]) : null;
}

// [MGOOOOOO] One course both ways: traced upright where the launch or upMap leaves it, then on revMap flipped, settled on its ceiling and traced, judged against the upright run's mirror; why it fails, or null.
async function mirrorCourse(c, traces, name, { upMap, revMap, input, tics, gapsOf, prepare = async () => {} }) {
  if (upMap) await enterMap(c, upMap);
  await prepare(c);
  await cap.waitTics(c, SETTLE_TICS);
  const up = traces[`${name} upright`] = await trace(c, input, tics);
  const gaps = gapsOf(up);
  if (gaps.length) return `${name}: the upright run missed what it tests: ${gaps.join(", ")}`;
  await enterMap(c, revMap);
  await prepare(c);
  await exec(c, "give ZXFlipGravity");
  await cap.waitTics(c, SETTLE_TICS);
  const settled = await readRow(c);
  if (!restsOnCeiling(settled)) return `${name}: flipped, it never came to rest on the ceiling: ${rowText(settled)} ceilingz ${settled.ceilingz}`;
  const rev = traces[`${name} reversed`] = await trace(c, input, tics);
  const miss = firstMismatch(up, rev);
  return miss ? `${name}: tic ${miss.tic} does not mirror (${miss.fields.join(", ")}): want ${rowText(miss.want)}; got ${rowText(miss.got)}` : null;
}

// [MGOOOOOO] Both courses mirrored (MAP01 against MAP02, MAP03 against MAP04); on MAP02 a savegame, a ceiling's steps and turning back; in MAP04's room a secret found and floor damage spared on its ceiling, a morph and back, and the floor's damage once turned back.
export async function judgeLaunch(c, inst, label) {
  const traces = {};
  // [MGOOOOOO] A failure keeps every run's rows, to see where they part.
  const fail = (why) => {
    const file = path.join(os.tmpdir(), "fuactl-reversegravity-trace.json");
    fs.writeFileSync(file, JSON.stringify(traces));
    return { line: `FAIL ${label}: ${why} (rows in ${file})`, failed: 1 };
  };
  const first = await mirrorCourse(c, traces, "course 1", { revMap: "MAP02", input: INPUT, tics: TRACE_TICS, gapsOf: courseGaps });
  if (first) return fail(first);

  await cap.waitTics(c, 35);
  const before = await readRow(c);
  await exec(c, "save fuactl_reversegravity.zds");
  await cap.waitTics(c, 5);
  await exec(c, "load fuactl_reversegravity.zds");
  await cap.waitInLevel(c, undefined, { pressThrough: true });
  await cap.waitTics(c, 35);
  const loaded = await readRow(c);
  if (!restsOnCeiling(loaded) || Math.abs(loaded.z - before.z) > TOLERANCE) return fail(`a loaded game lost the flip: before ${rowText(before)}; after ${rowText(loaded)}`);

  // [MGOOOOOO] Walking its ceiling back west, it steps on the ceiling's flat.
  await exec(c, "+back");
  await cap.waitTics(c, 20);
  const heard = stepSounds(await exec(c, "listsoundchannels"));
  await exec(c, "-back");
  if (!heard[STEP_SOUND]) return fail(`walking its ceiling, it played no ${STEP_SOUND}`);

  await exec(c, "give ZXUnflipGravity");
  await cap.waitTics(c, SETTLE_TICS);
  const back = await readRow(c);
  if (!(Math.abs(back.z - back.floorz) <= TOLERANCE && Math.abs(back.vz) <= TOLERANCE)) return fail(`turned back, it never came to rest on the floor: ${rowText(back)} floorz ${back.floorz}`);

  const second = await mirrorCourse(c, traces, "course 2", { upMap: "MAP03", revMap: "MAP04", input: INPUT2, tics: TRACE2_TICS, gapsOf: course2Gaps, prepare: hurtable });
  if (second) return fail(second);

  // [MGOOOOOO] Into the room still reversed: on its ceiling it finds the secret and its floor never hurts it.
  const arrived = traces["course 2 reversed"].at(-1);
  await exec(c, "puke 3");
  await cap.waitTics(c, ROOM_TICS);
  const inRoom = await readRow(c);
  if (!restsOnCeiling(inRoom) || inRoom.health !== arrived.health) return fail(`on the room's ceiling it was hurt or did not rest: health ${arrived.health} then ${rowText(inRoom)}`);
  const secrets = foundSecrets(await exec(c, "puke 2"));
  if (secrets !== 1) return fail(`resting on the room's ceiling it found ${secrets} secrets, not 1`);

  // [MGOOOOOO] A morph and its undoing each keep the flip, hanging from the same ceiling.
  for (const cls of ["PigPlayer", "ZXGravityStepper"]) {
    await exec(c, "morphme");
    await cap.waitTics(c, 35);
    const row = await readRow(c);
    if (row.cls !== cls || !restsOnCeiling(row)) return fail(`after morphme it is ${row.cls}, not ${cls} resting on the ceiling: ${rowText(row)}`);
  }

  // [MGOOOOOO] Turned back, it falls to the room's floor, which hurts.
  const unmorphed = await readRow(c);
  await exec(c, "give ZXUnflipGravity");
  await cap.waitTics(c, ROOM_TICS);
  const fallen = await readRow(c);
  if (!(near(fallen.z, fallen.floorz) && fallen.health < unmorphed.health)) return fail(`turned back in the room, its floor never hurt it: health ${unmorphed.health} then ${rowText(fallen)}`);
  return { line: `PASS ${label}: two courses mirror (${TRACE_TICS} and ${TRACE2_TICS} tics), the flip survives a savegame, steps on the ceiling, finds a secret its floor's damage spares, survives a morph and turns back`, failed: 0 };
}

export const SIDES = [{ name: "rg", launchCvars: { ...MUTE, cl_run: 1 } }];

runScenarioIfMain(import.meta.url, () => ({ name: "reversegravity", wad: buildReverseGravityPk3(), maps: ["MAP01"], sides: SIDES, judgeLaunch }), compareEachLaunch);
