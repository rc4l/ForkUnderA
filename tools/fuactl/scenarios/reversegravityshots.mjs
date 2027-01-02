// [MGOOOOOO] Reverse gravity (features/reverse-gravity) on a player's shots and spawns: one kit of codepointers fired upright and again reversed in the room's mirror, exit 0 when every missile, spawn and puff lies where the half-turned body puts it (side offsets and turns flipped, heights hung from its top, vertical speeds and pitches turned over, absolute ones left in the world's frame), DECORATE's pitch and A_SetPitch work in its own frame, and its eye sees past a ledge as the upright one does.
//
// usage:  node scenarios/reversegravityshots.mjs [port]
import { UdmfMap, wad, mapLumps, pk3 } from "../src/udmf.mjs";
import { PCD, ACSF, acsScripts, callFunc } from "../src/acs.mjs";
import { runScenarioIfMain, compareEachLaunch, MUTE } from "../src/template.mjs";
import { stepPausedTics } from "../src/shot.mjs";
import * as cap from "../src/capture.mjs";
import { MIRROR } from "./reversegravity.mjs";
import fs from "node:fs";
import os from "node:os";
import path from "node:path";

const WALL = { texturemiddle: "STARTAN2" };
const STEP = { texturetop: "STARTAN2", texturebottom: "STEP1" };

// [MGOOOOOO] The room, and where the player stands in it facing east to fire across it.
export const ROOM = { x1: 1024, y1: 1024, height: 256 };
export const START = { x: 128, y: 512 };
// [MGOOOOOO] A ledge north of the player and a watcher past it: the eye three quarters up the player sees over it (under it on the mirror), an eye a quarter up would not.
export const LEDGE = { x0: 64, x1: 192, y0: 640, y1: 704, height: 40 };
export const WATCHER = { x: 128, y: 896, tid: 60, ednum: 20293, hungEdnum: 20294 };
// [MGOOOOOO] The player's pitch upright, looking down; its mirror reversed. Every angle here is a whole step of the 8192-entry sine table, so a turn and its mirror read the same entry.
export const PITCH = 10.546875;

// [MGOOOOOO] The room upright, or its mirror about MIRROR with the ledge hanging from the ceiling and the watcher hung beside it.
export function buildRoom(mirrored) {
  const m = new UdmfMap();
  const floor = mirrored ? MIRROR - ROOM.height : 0;
  const flats = { texturefloor: "FLOOR4_8", textureceiling: "CEIL3_5", lightlevel: 192 };
  const room = m.room(0, 0, ROOM.x1, ROOM.y1, { heightfloor: floor, heightceiling: floor + ROOM.height, ...flats }, () => ({ side: WALL }));
  const ledge = mirrored ? { heightfloor: floor, heightceiling: floor + ROOM.height - LEDGE.height } : { heightfloor: LEDGE.height, heightceiling: ROOM.height };
  m.block(LEDGE.x0, LEDGE.y0, LEDGE.x1, LEDGE.y1, { ...ledge, ...flats }, room, () => STEP, () => STEP);
  m.thing({ x: WATCHER.x, y: WATCHER.y, angle: 270, type: mirrored ? WATCHER.hungEdnum : WATCHER.ednum, id: WATCHER.tid });
  m.thing({ x: START.x, y: START.y, angle: 0, type: 1 });
  return m;
}

// [MGOOOOOO] What each class the kit spawns must be on the mirror, and how many: "roll" for what is given in the body's frame, "world" for A_SpawnItemEx's absolute flags, "lift" for the grenade whose turn is random, "point" for a puff where a shot hits.
export const EXPECT = {
  ZXShotA: { how: "roll", count: 1 },
  ZXShotB: { how: "roll", count: 1 },
  ZXShotC: { how: "lift", count: 1 },
  ZXShotD: { how: "roll", count: 1 },
  ZXMarkA: { how: "roll", count: 1 },
  ZXMarkB: { how: "world", count: 1 },
  ZXMarkC: { how: "roll", count: 1 },
  ZXMarkD: { how: "roll", count: 1 },
  ZXMarkE: { how: "roll", count: 1 },
  ZXPuffA: { how: "point", count: 1 },
  ZXPuffB: { how: "point", count: 2 },
  ZXPuffC: { how: "point", count: 1 },
  ZXRailPuff: { how: "point", count: 1 },
};

// [MGOOOOOO] The kit's last two frames turn the player's pitch by A_SetPitch(pitch - set) and a block's pitch + block, as a weapon's recoil does.
export const RECOIL = { set: 4, block: 1 };

// [MGOOOOOO] A pitch no angle's bits hold, so DECORATE keeps it exact: written while flipped, it must read back in the upright frame after the flip back.
export const KEPT_PITCH = 10.1;

// [MGOOOOOO] A relative A_ChangeVelocity forward, left and up, whose PitchFromVel then turns the view, and Vel3DFromAngle along the view tipped this far up.
export const DASH = { x: 6, y: 3, z: 3 };
export const AIM = { speed: 10, up: 30 };
// [MGOOOOOO] The pitch the dash's speeds point along, as PitchFromVel reads it upright: up the screen is negative.
export const DASH_PITCH = (-Math.atan2(DASH.z, Math.hypot(DASH.x, DASH.y)) * 180) / Math.PI;

// [MGOOOOOO] A_SpawnItemEx's absolute position, angle and velocity flags together.
const SXF_ABSOLUTE = 2 | 4 | 8;
const SPREAD = "2.98828125, 1.9775390625";

const DECORATE = `
Actor ZXShotA
{
  Projectile
  Radius 4
  Height 8
  Speed 10
  States
  {
  Spawn:
    TNT1 A -1
    Stop
  }
}

Actor ZXShotB : ZXShotA { Height 12 Speed 12 }
Actor ZXShotC : ZXShotA { Height 6 Speed 8 }
Actor ZXShotD : ZXShotA { Height 10 Speed 14 }

Actor ZXMarkA
{
  Radius 4
  Height 20
  +NOINTERACTION
  States
  {
  Spawn:
    TNT1 A -1
    Stop
  }
}

Actor ZXMarkB : ZXMarkA { Height 16 }
Actor ZXMarkC : ZXMarkA { Height 24 }
Actor ZXMarkD : ZXMarkA { Height 14 }
Actor ZXMarkE : ZXMarkA { Height 18 }

Actor ZXPuffA
{
  +NOINTERACTION
  +ALWAYSPUFF
  States
  {
  Spawn:
    TNT1 A 10
    Stop
  }
}

Actor ZXPuffB : ZXPuffA {}
Actor ZXPuffC : ZXPuffA {}
Actor ZXRailPuff : ZXPuffA {}

Actor ZXWatcher ${WATCHER.ednum}
{
  Radius 16
  Height 56
  +NOGRAVITY
  States
  {
  Spawn:
    TNT1 A -1
    Stop
  }
}

Actor ZXWatcherHung : ZXWatcher ${WATCHER.hungEdnum}
{
  +SPAWNCEILING
}

Actor ZXFireKit : CustomInventory
{
  States
  {
  Pickup:
    TNT1 A 0 A_FireCustomMissile("ZXShotA", 7.03125, 0, 10, 12, 0, 5.2734375)
    TNT1 A 0 A_FireProjectile("ZXShotB", -4.21875, 0, -6, 20, FPF_AIMATANGLE|FPF_NOAUTOAIM, -8.0859375)
    TNT1 A 0 A_ThrowGrenade("ZXShotC", 8, 10, 4, 0)
    TNT1 A 0 A_WeaponProjectile("ZXShotD", 6.0205078125, 3, 5, 9)
    TNT1 A 0 A_SpawnItemEx("ZXMarkA", 16, 8, 12, 2, 3, 4, 30.9375)
    TNT1 A 0 A_SpawnItemEx("ZXMarkB", 16, 8, 12, 2, 3, 4, 30.9375, ${SXF_ABSOLUTE})
    TNT1 A 0 A_SpawnItem("ZXMarkC", 24, 20, 0)
    TNT1 A 0 A_SpawnObject("ZXMarkD", 20.0390625, 12, -6, 7, 1, 2, 3)
    TNT1 A 0 A_SpawnItemEx("ZXMarkE", 16 * cos(-pitch), 0, 32 * (1 + sin(-pitch)), 0, 0, 2 * sin(-pitch))
    TNT1 A 0 A_FireBullets(0, 0, 1, 0, "ZXPuffA", FBF_NORANDOMPUFFZ|FBF_NOFLASH)
    TNT1 A 0 A_FireBullets(${SPREAD}, 2, 0, "ZXPuffB", FBF_NORANDOMPUFFZ|FBF_EXPLICITANGLE|FBF_NOFLASH)
    TNT1 A 0 A_CustomBulletAttack(${SPREAD}, 1, 0, "ZXPuffC", 0, CBAF_AIMFACING|CBAF_EXPLICITANGLE|CBAF_NORANDOMPUFFZ)
    TNT1 A 0 A_RailAttack(0, 6, 0, "", "", RGF_SILENT|RGF_EXPLICITANGLE|RGF_NORANDOMPUFFZ, 0, "ZXRailPuff", ${SPREAD}, 0, 0, 1.0, 1.0, "none", 4)
    TNT1 A 0 A_SetPitch(pitch - ${RECOIL.set})
    TNT1 A 0 { pitch = pitch + ${RECOIL.block}; }
    Stop
  }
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

Actor ZXPitchKeep : CustomInventory
{
  States
  {
  Pickup:
    TNT1 A 0 { pitch = ${KEPT_PITCH}; }
    Stop
  }
}

Actor ZXPitchEcho : CustomInventory
{
  States
  {
  Pickup:
    TNT1 A 0 A_SetPitch(pitch)
    Stop
  }
}

Actor ZXDash : CustomInventory
{
  States
  {
  Pickup:
    TNT1 A 0 { A_ChangeVelocity(${DASH.x}, ${DASH.y}, ${DASH.z}, CVF_RELATIVE|CVF_REPLACE); A_SetPitch(PitchFromVel()); }
    Stop
  }
}

Actor ZXAim : CustomInventory
{
  States
  {
  Pickup:
    TNT1 A 0 Vel3DFromAngle(${AIM.speed}, angle, pitch - ${AIM.up})
    Stop
  }
}
`;

// [MGOOOOOO] Script 2 logs SIGHT_MARK and whether its activator sees the watcher.
export const SIGHT_MARK = "zxsight ";

export function sightScript() {
  const logSight = [PCD.BEGINPRINT, PCD.PUSHNUMBER, 0, PCD.PRINTSTRING, ...callFunc(ACSF.CheckSight, [0, WATCHER.tid, 0]), PCD.PRINTNUMBER, PCD.ENDLOG, PCD.TERMINATE];
  return acsScripts([{ code: logSight, number: 2, open: false }], [SIGHT_MARK]);
}

// [MGOOOOOO] Whether the watcher was seen, out of script 2's log line.
export function seen(text) {
  const m = new RegExp(`${SIGHT_MARK}(\\d+)`).exec(String(text));
  return m ? Number(m[1]) : null;
}

export function buildShotsPk3() {
  const map = (name, mirrored) => ({ name: `maps/${name}.wad`, data: wad(mapLumps(name, buildRoom(mirrored), { behavior: sightScript() })) });
  return pk3([
    map("MAP01", false),
    map("MAP02", true),
    { name: "decorate.txt", data: DECORATE },
    { name: "mapinfo.txt", data: `map MAP01 "Upright"\n{\n}\nmap MAP02 "Reversed"\n{\n}\n` },
  ]);
}

const near = (a, b, tolerance) => Math.abs(a - b) <= tolerance;
// [MGOOOOOO] Positions come at a thousandth and speeds round once in fixed point each way.
export const TOLERANCE = 0.01;
const turnedAngle = (a) => (360 - a) % 360;
const angleNear = (a, b) => Math.min(Math.abs(a - b), 360 - Math.abs(a - b)) <= TOLERANCE;

// [MGOOOOOO] Where a reversed actor should be for an upright one, by how it mirrors; py is the player's y, the roll's axis.
export function mirrored(r, how, py) {
  const box = MIRROR - r.z - r.hgt;
  if (how === "point") return { ...r, y: 2 * py - r.y, z: MIRROR - r.z };
  if (how === "lift") return { ...r, z: box, vz: -r.vz };
  if (how === "world") return { ...r, z: box, vz: -r.vz };
  return { ...r, y: 2 * py - r.y, z: box, vy: -r.vy, vz: -r.vz, angle: turnedAngle(r.angle) };
}

// [MGOOOOOO] The fields each way of mirroring holds: a puff's angle is the wall's, and a grenade's turn is random.
const FIELDS = { roll: ["x", "y", "z", "vx", "vy", "vz", "angle"], world: ["x", "y", "z", "vx", "vy", "vz", "angle"], lift: ["z", "vz"], point: ["x", "y", "z"] };

// [MGOOOOOO] What does not mirror between an upright firing and a reversed one, each its player's row and the kit's actors by class.
export function judgeShots(up, rev) {
  const problems = [];
  if (up.sight !== 1) problems.push(`upright, it did not see the watcher over the ledge (${up.sight})`);
  if (rev.sight !== 1) problems.push(`reversed, it did not see the watcher under the ledge (${rev.sight})`);
  if (up.tics !== rev.tics) problems.push(`the kit's actors showed after ${up.tics} tics upright but ${rev.tics} reversed`);
  // [MGOOOOOO] The kit's recoil turns an upright view down by its sum, and a half-turned one, taking it in its own frame, the world's other way.
  const recoiled = PITCH - RECOIL.set + RECOIL.block;
  if (!near(up.pitch, recoiled, TOLERANCE)) problems.push(`upright, the kit's recoil left the pitch at ${up.pitch}, not ${recoiled}`);
  if (!near(rev.pitch, -up.pitch, TOLERANCE)) problems.push(`reversed, the kit's recoil left the pitch at ${rev.pitch}, not ${-up.pitch}`);
  if (!near(rev.kept, -KEPT_PITCH, TOLERANCE)) problems.push(`a pitch of ${KEPT_PITCH} written flipped read back as ${rev.kept} upright, not ${-KEPT_PITCH}`);
  // [MGOOOOOO] Each move must push the upright player off its floor, and the reversed one the mirror way: forward kept, side and vertical speeds turned over.
  for (const k of ["dash", "aim"]) {
    const a = up.moves[k], b = rev.moves[k];
    if (!(a.vz > 1)) problems.push(`upright, the ${k} left a vertical speed of ${a.vz}, not off the floor`);
    if (!near(b.vx, a.vx, TOLERANCE) || !near(b.vy, -a.vy, TOLERANCE) || !near(b.vz, -a.vz, TOLERANCE)) problems.push(`reversed, the ${k} left speeds (${b.vx}, ${b.vy}, ${b.vz}), not (${a.vx}, ${-a.vy}, ${-a.vz})`);
  }
  if (!near(up.moves.dash.pitch, DASH_PITCH, TOLERANCE)) problems.push(`upright, PitchFromVel turned the view to ${up.moves.dash.pitch}, not ${DASH_PITCH}`);
  if (!near(rev.moves.dash.pitch, -up.moves.dash.pitch, TOLERANCE)) problems.push(`reversed, PitchFromVel turned the view to ${rev.moves.dash.pitch}, not ${-up.moves.dash.pitch}`);
  for (const [cls, { how, count }] of Object.entries(EXPECT)) {
    const a = up.actors.filter((r) => r.c === cls);
    const b = rev.actors.filter((r) => r.c === cls);
    if (a.length !== count || b.length !== count) { problems.push(`${cls}: ${a.length} upright and ${b.length} reversed, not ${count}`); continue; }
    a.forEach((r, i) => {
      const want = mirrored(r, how, up.player.y);
      const off = FIELDS[how].filter((f) => !(f === "angle" ? angleNear(want[f], b[i][f]) : near(want[f], b[i][f], TOLERANCE)));
      if (off.length) problems.push(`${cls}: ${off.map((f) => `${f} ${Number(b[i][f]).toFixed(3)} not ${Number(want[f]).toFixed(3)}`).join(", ")}`);
    });
  }
  return problems;
}

const exec = (c, text) => cap.exec(c, text, { quietMs: 300 });
const { sleep } = cap;
// [MGOOOOOO] How long a flipped player has to rise to its ceiling and settle, and how many tics a paused give may take to reach the game.
const SETTLE_TICS = 70;
const MAX_FIRE_TICS = 4;
// [MGOOOOOO] Long enough for a console line to reach the paused game's next command.
const INPUT_SETTLE_MS = 150;

async function actors(c) {
  const w = await c.rpc("world.actors", { all: true });
  return w.actors || [];
}

// [MGOOOOOO] One firing where the launch or a map change left the player: stood at START with this pitch, flipped first when asked, its sight read, then the kit given while paused and stepped until its actors show.
async function fire(c, { pitch, flip }) {
  await cap.waitTics(c, 35);
  await c.rpc("player.setpos", { x: START.x, y: START.y, angle: 0, pitch });
  if (flip) {
    await exec(c, "give ZXFlipGravity");
    await cap.waitTics(c, SETTLE_TICS);
  }
  // [MGOOOOOO] Waits for script 2's own line, which a loaded machine's slow tic once held past the quiet wait.
  const sight = seen(await cap.exec(c, "puke 2", { until: new RegExp(`${SIGHT_MARK}\\d`), maxMs: 8000 }));
  await c.rpc("sim.pause", {});
  try {
    await cap.exec(c, "give ZXFireKit", { quietMs: 30 });
    await sleep(INPUT_SETTLE_MS);
    for (let tics = 1; tics <= MAX_FIRE_TICS; tics++) {
      await stepPausedTics(c, 1);
      const all = await actors(c);
      const kit = all.filter((r) => EXPECT[r.c]);
      if (kit.length) return { sight, tics, actors: kit, player: all.find((r) => r.player === 0), pitch: (await c.rpc("player.camera", {})).pitch };
    }
    return { sight, tics: null, actors: [], player: null, pitch: null };
  } finally {
    await c.rpc("sim.resume", {}).catch(() => {});
  }
}

// [MGOOOOOO] The player's speeds and view pitch once an item given while paused has moved it from rest, stepped until it does.
async function stepItem(c, item) {
  await c.rpc("sim.pause", {});
  try {
    await cap.exec(c, `give ${item}`, { quietMs: 30 });
    await sleep(INPUT_SETTLE_MS);
    for (let tics = 1; tics <= MAX_FIRE_TICS; tics++) {
      await stepPausedTics(c, 1);
      const me = (await actors(c)).find((r) => r.player === 0);
      if (me && (me.vx || me.vy || me.vz)) return { tics, vx: me.vx, vy: me.vy, vz: me.vz, pitch: (await c.rpc("player.camera", {})).pitch };
    }
    return { tics: null, vx: 0, vy: 0, vz: 0, pitch: null };
  } finally {
    await c.rpc("sim.resume", {}).catch(() => {});
  }
}

// [MGOOOOOO] The dash and then the aim, each from rest.
async function moves(c) {
  const dash = await stepItem(c, "ZXDash");
  await cap.waitTics(c, SETTLE_TICS);
  const aim = await stepItem(c, "ZXAim");
  await cap.waitTics(c, SETTLE_TICS);
  return { dash, aim };
}

// [MGOOOOOO] The world's pitch A_SetPitch(pitch) leaves once the flipped player has written KEPT_PITCH and turned back upright.
async function keptAcrossFlip(c) {
  await exec(c, "give ZXPitchKeep");
  await exec(c, "give ZXUnflipGravity");
  await cap.waitTics(c, SETTLE_TICS);
  await exec(c, "give ZXPitchEcho");
  await cap.waitTics(c, 2);
  return (await c.rpc("player.camera", {})).pitch;
}

// [MGOOOOOO] The kit fired upright on MAP01, then on MAP02 flipped to its ceiling, judged against the upright firing's mirror.
export async function judgeLaunch(c, inst, label) {
  const up = await fire(c, { pitch: PITCH, flip: false });
  if (!up.actors.length) return { line: `FAIL ${label}: upright, the kit spawned nothing within ${MAX_FIRE_TICS} tics`, failed: 1 };
  up.moves = await moves(c);
  await exec(c, "map MAP02");
  await cap.waitInLevel(c, undefined, { pressThrough: true });
  const rev = await fire(c, { pitch: -PITCH, flip: true });
  if (!rev.player || !near(rev.player.z + rev.player.hgt, MIRROR, TOLERANCE)) return { line: `FAIL ${label}: flipped, it never hung from the ceiling (${JSON.stringify(rev.player)})`, failed: 1 };
  rev.moves = await moves(c);
  rev.kept = await keptAcrossFlip(c);
  const problems = judgeShots(up, rev);
  if (problems.length) {
    // [MGOOOOOO] A failure keeps both firings, to see where they part.
    const file = path.join(os.tmpdir(), "fuactl-reversegravityshots.json");
    fs.writeFileSync(file, JSON.stringify({ up, rev }));
    return { line: `FAIL ${label}: ${problems.join("; ")} (firings in ${file})`, failed: 1 };
  }
  return { line: `PASS ${label}: ${Object.keys(EXPECT).length} classes of shots, spawns and puffs mirror the half-turned body, and it sees past the ledge both ways`, failed: 0 };
}

// [Doruk-Aksoy] And again with every shot turned onto the crosshair, whose aim must turn over with the player too (features/accurate-aim).
export const SIDES = [{ name: "rgshots", launchCvars: { ...MUTE } }, { name: "rgaccurate", launchCvars: { ...MUTE, sv_accuratecrosshair: 1 } }];

runScenarioIfMain(import.meta.url, () => ({ name: "reversegravityshots", wad: buildShotsPk3(), maps: ["MAP01"], sides: SIDES, judgeLaunch }), compareEachLaunch);
