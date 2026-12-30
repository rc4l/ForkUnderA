// [Kaori-Chani] A walker wandering a pen, actors a script steps, removes mid-glide and spawns
// again in another, gunners firing straight missiles down a hall and a Lost Soul charging to and
// fro down another, before threaded clients: exit 0 when no missile's, charge's or leave's mirror
// is drawn still on a frame its pose moved, the [snap] frame pose lines giving each kind's figures.
//
// usage:  node scenarios/netposeframe.mjs
import { UdmfMap, wad, mapLumps, pk3 } from "../src/udmf.mjs";
import { acsScripts, callSpecial, PCD, SCRIPT } from "../src/acs.mjs";
import { SPECIAL } from "../src/doomnums.mjs";
import { runScenarioIfMain, compareNetplay } from "../src/template.mjs";
import { SNAP_SERVER_CVARS, readEngineLog } from "../src/netplay.mjs";
import * as cap from "../src/capture.mjs";
import { who, result } from "../src/netacs.mjs";
import { parseConsoleJson } from "../src/telemetry.mjs";
import { threadedOf, machineFaults } from "./unlaggedhit.mjs";

export const WALKER = "ZxPoseWalker", WALKER_ED = 20681, LEAVER = "ZxPoseLeaver";
export const GUNNER = "ZxPoseGunner", GUNNER_ED = 20682, BALL = "ZxPoseBall";
export const CHARGER = "ZxPoseCharger", CHARGER_ED = 20683, TARGET = "ZxPoseTarget";
// [Kaori-Chani] The walkers' speed and tics a step, the missiles' speed, the gunners' tics between
// shots and the height they fire at, and the charge's speed.
export const WALK_SPEED = 8, STEP_TICS = 3, BALL_SPEED = 10, FIRE_TICS = 35, FIRE_HEIGHT = 32;
export const CHARGE_SPEED = 10;
// [Kaori-Chani] The rooms as [x0, y0, x1, y1]: the players', the walker's pen, the leavers' pen,
// the missiles' hall and the charge's, all well inside the near tier from the players' start.
export const ROOMS = { start: [0, 0, 512, 512], walker: [640, 0, 1152, 512],
  leavers: [1280, 0, 1792, 512], missiles: [0, 640, 2048, 896], charge: [0, 1024, 2048, 1280] };
// [Kaori-Chani] The gunners' y down the missiles' hall, and the x they stand at.
export const GUNNER_X = 64, GUNNER_YS = [704, 832];
// [Kaori-Chani] The leavers' spots and first TID; their steps, each STEP units every EVERY tics,
// a series the smoothing glides as netleavehold's; and the tics after a step to the removal and
// after it to the next spawn.
export const LEAVE_SPOTS = [[1312, 128], [1536, 128], [1312, 384], [1536, 384]];
export const LEAVE_TID = 21, STEPS = 6, STEP = 20, EVERY = 4, LEAVE_AFTER = 1, LEAVE_GAP = 35;
// [Kaori-Chani] The kinds judged, each of which must move on a measured frame; the walker slides on
// the copy's own blend, never drifting, and is only reported.
export const KINDS = ["missile", "charge", "leave"];
export const REPORTED = ["walker", ...KINDS, "other"];
// [Kaori-Chani] The burst: the clients' packets held each way past a leaver's cycle, released at
// once, then the time the leaves after it get to end, and how near a leave must end to its record.
export const CYCLE_TICS = STEPS * EVERY + LEAVE_AFTER + LEAVE_GAP;
export const BURST_PING = 20000, BURST_MS = 2200, SETTLE_MS = 3500, LEAVE_TOL = 0.07;
// [Kaori-Chani] The most bursts made, as one catches a client's leaver mid-step or not by chance.
export const BURST_TRIES = 6;
// [Kaori-Chani] The shot: the target's spot on the player's line of fire, its TID and script, the
// tics it stands, takes between its two steps north, leaves after them and waits gone (a cycle of
// 37, odd), and the gun; a script's first move is drawn as a teleport, at once, and one within four
// tics of it as motion, which the smoothing pays over the tics between.
export const TARGET_AT = [256, 160], TARGET_TID = 31, SHOT_SCRIPT = 2, GUN = "ZxPoseGun";
export const TARGET_STAND = 13, TARGET_PACE = 4, TARGET_LEAVE = 1, TARGET_GAP = 19;
export const TARGET_STEP = 8, GUN_SCRIPT = 3;
// [Kaori-Chani] The fire: windows of FIRE_MS at a shot a tic, each under the shot log's 128
// (kShotsKept) and read after it, and the target holds at least that must have a shot inside.
export const FIRE_MS = 3000, FIRE_WINDOWS = 6, SHOTS_KEPT = 128, MIN_HOLDS = 10;
// [Kaori-Chani] fua_snap_stats's window, the windows read after one let pass, and the tic rate.
export const STATS_S = 2, WINDOWS = 3, TICRATE = 35;
// [Kaori-Chani] ACS's Spawn and SetWeapon, which stock acs.mjs doesn't name, and its strings.
export const PCD_SPAWN = 149, PCD_SETWEAPON = 224;
export const STRINGS = [LEAVER, TARGET, GUN];

export const DECORATE = `
Actor ${WALKER} ${WALKER_ED}
{
  Monster
  Speed ${WALK_SPEED}
  Radius 20
  Height 56
  States
  {
  Spawn:
    POSS AABBCCDD ${STEP_TICS} A_Wander
    Loop
  }
}

Actor ${LEAVER}
{
  Radius 20
  Height 56
  States
  {
  Spawn:
    POSS A 10
    Loop
  }
}

Actor ${TARGET}
{
  Radius 20
  Height 56
  Health 1000000
  +SHOOTABLE
  +SOLID
  +DONTTHRUST
  +NOBLOOD
  States
  {
  Spawn:
    POSS A 10
    Loop
  }
}

Actor ${GUN} : Weapon
{
  Weapon.SelectionOrder 1
  +WEAPON.NOALERT
  States
  {
  Ready:
    PISG A 1 A_WeaponReady
    Loop
  Deselect:
    PISG A 1 A_Lower
    Loop
  Select:
    PISG A 1 A_Raise
    Loop
  Fire:
    PISG B 1 A_FireBullets(0, 0, 1, 5, "BulletPuff")
    PISG A 0 A_ReFire
    Goto Ready
  Spawn:
    PIST A -1
    Stop
  }
}

Actor ${GUNNER} ${GUNNER_ED}
{
  Radius 16
  Height 56
  +SOLID
  States
  {
  Spawn:
    TROO F ${FIRE_TICS} A_SpawnProjectile("${BALL}", ${FIRE_HEIGHT}, 0, 0, CMF_AIMDIRECTION)
    Loop
  }
}

Actor ${BALL}
{
  Projectile
  Radius 6
  Height 8
  Speed ${BALL_SPEED}
  Damage 0
  States
  {
  Spawn:
    BAL1 AB 4
    Loop
  Death:
    BAL1 CDE 4
    Stop
  }
}

Actor ${CHARGER} : LostSoul ${CHARGER_ED}
{
  States
  {
  Spawn:
    SKUL A 1
  See:
    SKUL A 0 A_SetAngle(angle + 180)
    SKUL A 0 A_ChangeFlag("SKULLFLY", 1)
    SKUL A 1 A_ChangeVelocity(${CHARGE_SPEED}, 0, 0, CVF_RELATIVE | CVF_REPLACE)
  Charge:
    SKUL AB 4
    Loop
  }
}
`;

const ROOM = { heightfloor: 0, heightceiling: 128, texturefloor: "FLOOR4_8",
  textureceiling: "CEIL3_5", lightlevel: 192 };
const centre = ([x0, y0, x1, y1]) => [(x0 + x1) / 2, (y0 + y1) / 2];

// [Kaori-Chani] A leaver spawned at its spot by its TID, facing east.
const spawnLeaver = (k) => [PCD.PUSHNUMBER, STRINGS.indexOf(LEAVER), PCD.PUSHNUMBER,
  LEAVE_SPOTS[k][0] * 65536, PCD.PUSHNUMBER, LEAVE_SPOTS[k][1] * 65536, PCD.PUSHNUMBER, 0,
  PCD.PUSHNUMBER, LEAVE_TID + k, PCD.PUSHNUMBER, 0, PCD_SPAWN, PCD.DROP];

// [Kaori-Chani] A leaver stepped STEP units east: SetActorPosition(tid, x + STEP, y, z, 0).
const stepLeaver = (k) => [PCD.PUSHNUMBER, LEAVE_TID + k, PCD.PUSHNUMBER, LEAVE_TID + k,
  PCD.GETACTORX, PCD.PUSHNUMBER, STEP * 65536, PCD.ADD, PCD.PUSHNUMBER, LEAVE_TID + k,
  PCD.GETACTORY, PCD.PUSHNUMBER, LEAVE_TID + k, PCD.GETACTORZ, PCD.PUSHNUMBER, 0,
  PCD.SETACTORPOSITION, PCD.DROP];

// [Kaori-Chani] The target spawned at its spot, facing east.
const spawnTarget = () => [PCD.PUSHNUMBER, STRINGS.indexOf(TARGET), PCD.PUSHNUMBER,
  TARGET_AT[0] * 65536, PCD.PUSHNUMBER, TARGET_AT[1] * 65536, PCD.PUSHNUMBER, 0, PCD.PUSHNUMBER,
  TARGET_TID, PCD.PUSHNUMBER, 0, PCD_SPAWN, PCD.DROP];

// [Kaori-Chani] The target stepped north: SetActorPosition(tid, x, y + TARGET_STEP, z, 0).
const stepTarget = () => [PCD.PUSHNUMBER, TARGET_TID, PCD.PUSHNUMBER, TARGET_TID, PCD.GETACTORX,
  PCD.PUSHNUMBER, TARGET_TID, PCD.GETACTORY, PCD.PUSHNUMBER, TARGET_STEP * 65536, PCD.ADD,
  PCD.PUSHNUMBER, TARGET_TID, PCD.GETACTORZ, PCD.PUSHNUMBER, 0, PCD.SETACTORPOSITION, PCD.DROP];

// [Kaori-Chani] Run on the server from the map's start: the leavers spawned, stepped, removed a tic
// after their last step, while the smoothing still glides them, and spawned again after a wait.
export const SCRIPTS = [{ number: 1, type: SCRIPT.OPEN, code: [
  ...LEAVE_SPOTS.flatMap((_, k) => spawnLeaver(k)),
  ...Array.from({ length: STEPS }, () => [PCD.DELAYDIRECT, EVERY,
    ...LEAVE_SPOTS.flatMap((_, k) => stepLeaver(k))]).flat(),
  PCD.DELAYDIRECT, LEAVE_AFTER,
  ...LEAVE_SPOTS.flatMap((_, k) => callSpecial(SPECIAL.Thing_Remove, [LEAVE_TID + k])),
  PCD.DELAYDIRECT, LEAVE_GAP,
  // [Kaori-Chani] Back to the script's first word, which acsScripts places at byte 8.
  PCD.GOTO, 8, PCD.TERMINATE] },
  // [Kaori-Chani] The shot configs', puked: the target spawned, standing, stepped twice and removed
  // a tic later, while the smoothing still owes most of the second, and spawned again after a wait.
  { number: SHOT_SCRIPT, type: SCRIPT.CLOSED, code: (start) => [...spawnTarget(),
    PCD.DELAYDIRECT, TARGET_STAND, ...stepTarget(), PCD.DELAYDIRECT, TARGET_PACE, ...stepTarget(),
    PCD.DELAYDIRECT, TARGET_LEAVE, ...callSpecial(SPECIAL.Thing_Remove, [TARGET_TID]),
    PCD.DELAYDIRECT, TARGET_GAP, PCD.GOTO, 8 + 4 * start, PCD.TERMINATE] },
  // [Kaori-Chani] Each player given the gun and switched to it as it enters, no cheat between.
  { number: GUN_SCRIPT, type: SCRIPT.ENTER, code: [PCD.PUSHNUMBER, STRINGS.indexOf(GUN),
    PCD.PUSHNUMBER, 1, PCD.GIVEINVENTORY, PCD.PUSHNUMBER, STRINGS.indexOf(GUN), PCD_SETWEAPON,
    PCD.DROP, PCD.TERMINATE] }];

export function buildPoseFrameMap() {
  const m = new UdmfMap();
  const wall = () => ({ side: { texturemiddle: "STARTAN2" } });
  for (const room of Object.values(ROOMS)) m.room(...room, ROOM, wall);
  const [sx] = centre(ROOMS.start);
  m.thing({ x: sx, y: 64, angle: 90, type: 1 });
  const [wx, wy] = centre(ROOMS.walker);
  m.thing({ x: wx, y: wy, angle: 0, type: WALKER_ED });
  for (const y of GUNNER_YS) m.thing({ x: GUNNER_X, y, angle: 0, type: GUNNER_ED });
  const [cx, cy] = centre(ROOMS.charge);
  m.thing({ x: cx, y: cy, angle: 0, type: CHARGER_ED });
  return m;
}

export function buildPoseFramePk3() {
  const behavior = acsScripts(SCRIPTS, STRINGS);
  return pk3([
    { name: "maps/MAP01.wad", data: wad(mapLumps("MAP01", buildPoseFrameMap(), { behavior })) },
    { name: "decorate.txt", data: DECORATE },
  ]);
}

const HEAD = new RegExp(String.raw`\[snap\] frame pose: (\d+) frames, ([\d.]+) mirrors a frame, `
  + String.raw`([\d.]+) ms a frame`, "g");
const CELL = new RegExp(String.raw`\[snap\] frame pose (\w+): (\d+) frames, (\d+) moving, (\d+) `
  + String.raw`drawn still while moving, (\d+) unsampled, the drawn place ([\d.]+) u off its pose `
  + String.raw`on average and ([\d.]+) at most \| at the fills (\d+) visits, (\d+) unsampled, `
  + String.raw`(\d+) anchored, (\d+) gave up(?: \| held (\d+) frames at the trace's reach, `
  + String.raw`(\d+) at the newest record)?(?: \| records missed: (\d+) drawn, (\d+) posed)?`,
  "g");

// [Kaori-Chani] The frame pose lines summed over a log's windows: the windows, frames, mirrors and
// time, and each kind's counts, null with no frames line.
export function readPose(text) {
  const heads = [...String(text ?? "").matchAll(HEAD)];
  if (!heads.length) return null;
  const pose = { windows: heads.length, frames: 0, mirrors: 0, ms: 0, kinds: {} };
  for (const [, frames, mirrors, ms] of heads) {
    pose.frames += Number(frames);
    pose.mirrors += Number(mirrors) * Number(frames);
    pose.ms += Number(ms) * Number(frames);
  }
  for (const [, kind, ...n] of String(text).matchAll(CELL)) {
    // [Kaori-Chani] The held counts are missing from pose 3's lines and the missed ones from pose
    // 4's, where they read 0.
    const [frames, moving, still, unsampledFrames, offMean, offMax, visits, unsampled, anchored,
      gaveUp, heldReach, heldRecord, drawnMissed, posedMissed] = n.map((v) => Number(v ?? 0));
    const k = pose.kinds[kind] ??= { frames: 0, moving: 0, still: 0, unsampledFrames: 0,
      offSum: 0, offMax: 0, visits: 0, unsampled: 0, anchored: 0, gaveUp: 0, heldReach: 0,
      heldRecord: 0, drawnMissed: 0, posedMissed: 0 };
    k.frames += frames;
    k.moving += moving;
    k.still += still;
    k.unsampledFrames += unsampledFrames;
    k.offSum += offMean * frames;
    k.offMax = Math.max(k.offMax, offMax);
    k.visits += visits;
    k.unsampled += unsampled;
    k.anchored += anchored;
    k.gaveUp += gaveUp;
    k.heldReach += heldReach;
    k.heldRecord += heldRecord;
    k.drawnMissed += drawnMissed;
    k.posedMissed += posedMissed;
  }
  return pose;
}

// [Kaori-Chani] How many of fua_csnap_pauselog's lines a FAIL line carries, the rest counted.
export const PAUSES_TOLD = 6;
// [Kaori-Chani] A client's lines of fua_csnap_pauselog as one text, "" for none.
export function pausesIn(log) {
  const lines = [...String(log ?? "").matchAll(/pauselog: ([^\r\n]*)/g)].map((m) => m[1]);
  const left = lines.length - PAUSES_TOLD;
  return lines.slice(0, PAUSES_TOLD).join("; ") + (left > 0 ? `; and ${left} more` : "");
}
// [Kaori-Chani] And its fills a newer snapshot came after before the next, of those taken.
export function lateFills(log) {
  let late = 0, fills = 0;
  for (const m of String(log ?? "").matchAll(/late snapshots: (\d+) of (\d+) fills/g)) {
    late += Number(m[1]);
    fills += Number(m[2]);
  }
  return `${late} of ${fills} fills had a newer snapshot come before the next`;
}

// [Kaori-Chani] A kind's figures: drawn still of moving, the gap, the frames held at a reach or a
// record, the records missed, and the fill's anchors given up and quiet samples failed.
export function poseCell(kind, k) {
  if (!k) return `${kind} none`;
  const mean = k.frames ? k.offSum / k.frames : 0;
  return `${kind} ${k.still}/${k.moving} moving frames still, off ${mean.toFixed(2)} u (most `
    + `${k.offMax.toFixed(2)}), ${k.unsampledFrames} unsampled frames, ${k.heldReach} held at the `
    + `reach and ${k.heldRecord} at the record, ${k.drawnMissed} draws and ${k.posedMissed} poses `
    + `missed, at the fills ${k.gaveUp}/`
    + `${k.anchored} anchors gave up and ${k.unsampled}/${k.visits} samples failed`;
}

// [Kaori-Chani] One client's faults and figures: more than one frame a tic, and each kind moving on
// a measured frame and never drawn still then.
export function judgePose(pose, statsS = STATS_S) {
  if (!pose) return { faults: ["no [snap] frame pose line, so its pose source never ran"],
    figures: "no frame pose lines" };
  const faults = [];
  const perTic = pose.frames / (pose.windows * statsS * TICRATE);
  if (!(perTic > 1)) faults.push(`${perTic.toFixed(2)} frames a tic, not more than one`);
  for (const kind of KINDS) {
    const k = pose.kinds[kind];
    if (!k || !k.moving) faults.push(`no ${kind} moved on a measured frame`);
    else if (k.still) faults.push(`${kind}: ${k.still} of ${k.moving} moving frames drawn still`);
  }
  const ms = pose.frames ? pose.ms / pose.frames : 0;
  const mirrors = pose.frames ? pose.mirrors / pose.frames : 0;
  const figures = `${perTic.toFixed(1)} frames a tic, ${mirrors.toFixed(1)} mirrors and `
    + `${ms.toFixed(3)} ms a frame; ${REPORTED.map((kind) => poseCell(kind,
      pose.kinds[kind])).join("; ")}`;
  return { faults, figures };
}

const LEAVE_LINE = new RegExp(String.raw`^(?:\[[\d:]+\] )?leavelog: id (\d+) leaves at tic `
  + String.raw`(\d+): newest x (-?[\d.]+) at tic .*, drawn x (-?[\d.]+): (held|never held)$`);
const END_LINE = new RegExp(String.raw`^(?:\[[\d:]+\] )?leavelog: id (\d+) hold ends \((.+?)\) `
  + String.raw`at tic (\d+) after .*, last drawn x (-?[\d.]+)$`);

// [Kaori-Chani] A log's leaves in order from fua_csnap_leavelog: the id, its tic, its newest x,
// where it was drawn as it left, whether it was held, and the way, tic and last drawn x its hold
// ended at.
export function readLeaves(text) {
  const leaves = [], open = new Map();
  for (const line of String(text ?? "").split(/\r?\n/)) {
    const m = LEAVE_LINE.exec(line);
    if (m) {
      const leave = { id: Number(m[1]), tic: Number(m[2]), newest: Number(m[3]),
        drawn: Number(m[4]), held: m[5] === "held", end: null };
      leaves.push(leave);
      if (leave.held) open.set(leave.id, leave);
      continue;
    }
    const e = END_LINE.exec(line);
    if (e && open.has(Number(e[1]))) {
      open.get(Number(e[1])).end = { way: e[2], tic: Number(e[3]), x: Number(e[4]) };
      open.delete(Number(e[1]));
    }
  }
  return leaves;
}

// [Kaori-Chani] One client's faults over its leaves: one gone short of its record unheld, a hold
// ended short of it, or no leave drawn half a step short, which only the burst makes.
export function judgeLeaves(leaves) {
  const faults = [];
  const off = (l, x) => Math.abs(l.newest - x);
  for (const l of leaves) {
    if (!l.held && off(l, l.drawn) > LEAVE_TOL)
      faults.push(`id ${l.id} went ${off(l, l.drawn).toFixed(2)} u from its record, never held`);
    else if (l.end && off(l, l.end.x) > LEAVE_TOL)
      faults.push(`id ${l.id}'s hold ended (${l.end.way}) ${off(l, l.end.x).toFixed(2)} u short`);
  }
  const burst = leaves.filter((l) => off(l, l.drawn) > STEP / 2).length;
  if (!burst) faults.push("no leave was drawn half a step short, so the burst missed every leave");
  const held = leaves.filter((l) => l.held).length;
  return { faults, figures: `${leaves.length} leaves, ${burst} in the burst, ${held} held`,
    caught: burst > 0 };
}

// [Kaori-Chani] Bursts till each client has caught a leave, BURST_TRIES at most, and gives the
// bursts made with the last judging of all a client's leaves since the first.
export async function burstTillCaught(burst, judge, tries = BURST_TRIES) {
  for (let made = 1; ; made++) {
    await burst();
    const judged = judge();
    if ((made >= tries) || judged.every((j) => j.caught)) return { made, judged };
  }
}

// [Kaori-Chani] The burst config: every client's packets held past a cycle and released at once,
// and each client's leaves after it judged; sent, as the leave log keeps the engine talking.
export async function judgeBurst(set, label) {
  for (const m of set.clients) {
    for (const text of ["fua_client_gamethread 1", "cl_capfps 0", "fua_csnap_leavelog 1"])
      await cap.send(m.c, text);
  }
  await cap.sleep(1000);
  const from = new Map(set.clients.map((m) => [m, readEngineLog(m.inst).length]));
  const { made, judged } = await burstTillCaught(async () => {
    await Promise.all(set.clients.map((m) => cap.send(m.c, `fua_net_fakeping ${BURST_PING}`)));
    await cap.sleep(BURST_MS);
    await Promise.all(set.clients.map((m) => cap.send(m.c, "fua_net_fakeping 0")));
    await cap.sleep(SETTLE_MS);
  }, () => set.clients.map((m) =>
    judgeLeaves(readLeaves(readEngineLog(m.inst).slice(from.get(m))))));
  const faults = [], figures = [`${made} of ${BURST_TRIES} bursts`];
  for (const [i, m] of set.clients.entries()) {
    faults.push(...judged[i].faults.map((f) => `${who(m)}: ${f}`));
    figures.push(`${who(m)}: ${judged[i].figures}`);
    await cap.send(m.c, "fua_csnap_leavelog 0");
    await cap.send(m.c, "fua_client_gamethread 0");
  }
  const res = result(label, faults, "every leave after the burst went at its record");
  return { ...res, line: `${res.line} | ${figures.join(" || ")}` };
}

// [Kaori-Chani] A window's traced shots in order from the first a tic before another, as the gun's
// fire settles.
export function steadyShots(client) {
  const shots = (client ?? []).filter((s) => s.traced).sort((a, b) => a.n - b.n);
  const start = shots.findIndex((s, i) => (i + 1 < shots.length)
    && (shots[i + 1].tic - s.tic === 1));
  return (start < 0) ? [] : shots.slice(start);
}

// [Kaori-Chani] The shooter's faults over its fire windows: invalid unless the gun fired a tic
// apart and MIN_HOLDS target holds had a shot inside, from the tic it left to the one before its
// hold ended, as each tic's fill comes before its shots; and any shot inside that hit the target.
export function judgeShotHolds(leaves, windows) {
  const gone = leaves.filter((l) => l.newest === TARGET_AT[0]);
  const holds = gone.filter((l) => l.held && l.end);
  const gaps = [], inHold = [], hit = [], covered = new Set();
  let served = 0;
  for (const { client, server } of windows) {
    const shots = steadyShots(client);
    const byN = new Map((server ?? []).map((s) => [s.n, s]));
    for (let i = 1; i < shots.length; i++) gaps.push(shots[i].tic - shots[i - 1].tic);
    for (const s of shots) {
      const h = holds.find((l) => (s.tic >= l.tic) && (s.tic < l.end.tic));
      if (!h) continue;
      covered.add(h);
      inHold.push(s);
      if (s.hitNetId === h.id) hit.push({ s, h });
      if (byN.get(s.n)?.hitNetId === h.id) served++;
    }
  }
  gaps.sort((a, b) => a - b);
  const cadence = gaps.length ? gaps[Math.floor(gaps.length / 2)] : null;
  const faults = [];
  if (cadence === null)
    faults.push("the gun fired no two shots a tic apart, so the shot tested nothing");
  else if (cadence !== 1)
    faults.push(`the gun fired every ${cadence} tics, not every tic, so the shot tested nothing`);
  if (!holds.length) faults.push("no target's leave was held, so the shot tested nothing");
  else if (covered.size < MIN_HOLDS)
    faults.push(`${covered.size} of ${holds.length} target holds had a shot inside, under `
      + `${MIN_HOLDS}, so the shot tested too little`);
  if (hit.length) {
    const { s, h } = hit[0];
    faults.push(`${hit.length} of ${inHold.length} shots inside a hold hit the held target, the `
      + `first shot ${s.n} at tic ${s.tic} on id ${h.id}, held from tic ${h.tic}`);
  }
  return { faults, figures: `${holds.length} of ${gone.length} targets held, `
    + `${covered.size} with a shot inside, ${inHold.length} shots inside them, `
    + `${hit.length} hit the held target and ${served} the server's, over `
    + `${windows.length} fire windows with shots ${cadence ?? "never"} tic apart` };
}

const report = async (c) => {
  const j = parseConsoleJson(await cap.exec(c, "fua_unlagged_report", cap.SLOW_COMMAND));
  return j && Array.isArray(j.shots) ? j : { shots: [] };
};

// [Kaori-Chani] The shot config: the player holds the gun's fire through the target's spot in
// windows while the script cycles it, each window's shots read before the log drops them.
export async function judgeShot(set, label, config = {}) {
  const sc = set.server.c, shooter = set.clients[0];
  const threadedWas = await threadedOf(shooter.c);
  // [Kaori-Chani] After the join, as a client takes a dev-mode setting only from a cheats server.
  if (config.threaded) {
    await cap.exec(shooter.c, "fua_client_gamethread 1", { quietMs: 100 });
    await cap.waitTics(sc, 35);
  }
  const from = readEngineLog(shooter.inst).length;
  await cap.send(shooter.c, "fua_csnap_leavelog 1");
  await cap.exec(sc, `puke ${SHOT_SCRIPT}`, { quietMs: 120 });
  const windows = [];
  for (let w = 0; w < FIRE_WINDOWS; w++) {
    for (const c of [sc, shooter.c])
      await cap.exec(c, "fua_unlagged_report reset", { quietMs: 120 });
    await cap.send(shooter.c, "+attack");
    await cap.sleep(FIRE_MS);
    await cap.send(shooter.c, "-attack");
    await cap.waitTics(sc, 10);
    windows.push({ client: (await report(shooter.c)).shots, server: (await report(sc)).shots });
  }
  await cap.waitTics(sc, 35);
  await cap.send(shooter.c, "fua_csnap_leavelog 0");
  const leaves = readLeaves(readEngineLog(shooter.inst).slice(from));
  const judged = judgeShotHolds(leaves, windows);
  const threadedNow = await threadedOf(shooter.c);
  const ran = (threadedNow === null) ? null : threadedNow - (threadedWas ?? 0);
  judged.faults.push(...machineFaults(config, ran, 0));
  if (config.threaded) await cap.exec(shooter.c, "fua_client_gamethread 0", { quietMs: 100 });
  const res = result(label, judged.faults.map((f) => `${who(shooter)}: ${f}`),
    "no shot inside a target's hold hit it");
  return { ...res, line: `${res.line} | ${who(shooter)}: ${judged.figures}` };
}

export async function judgeNetplay(set, label, { config } = {}) {
  if (config?.burst) return judgeBurst(set, label);
  if (config?.shot) return judgeShot(set, label, config);
  for (const m of set.clients) {
    await cap.exec(m.c, "fua_client_gamethread 1", { quietMs: 100 });
    await cap.exec(m.c, "cl_capfps 0", { quietMs: 100 });
    await cap.exec(m.c, "fua_csnap_pauselog 1", { quietMs: 100 });
    await cap.exec(m.c, `fua_snap_stats ${STATS_S}`, { quietMs: 100 });
  }
  // [Kaori-Chani] One window let pass, as the first report covers frames from before the threads.
  await cap.sleep(STATS_S * 1000 + 500);
  const from = new Map(set.clients.map((m) => [m, readEngineLog(m.inst).length]));
  await cap.sleep(STATS_S * 1000 * WINDOWS);
  const faults = [], figures = [];
  for (const m of set.clients) {
    const log = readEngineLog(m.inst).slice(from.get(m)), pauses = pausesIn(log);
    const judged = judgePose(readPose(log));
    figures.push(`${who(m)}: ${lateFills(log)}${pauses && `, paused: ${pauses}`}`);
    faults.push(...judged.faults.map((f) => `${who(m)}: ${f}`));
    figures.push(`${who(m)}: ${judged.figures}`);
    // [Kaori-Chani] Sent, as the stats keep the engine talking past exec's quiet wait.
    await cap.send(m.c, "fua_snap_stats 0");
    await cap.send(m.c, "fua_csnap_pauselog 0");
    await cap.send(m.c, "fua_client_gamethread 0");
  }
  const res = result(label, faults, "no mirror drawn still on a frame its pose moved");
  return { ...res, line: `${res.line} | ${figures.join(" || ")}` };
}

// [Kaori-Chani] Level 3, a player and an observer, on LAN and at 40 ms, the clients smoothing
// every entity's steps: a leave is held only while its smoothing owes or its record is ahead, and
// at the default population (players alone) a leaver slides, never owing.
const AT3 = { ...SNAP_SERVER_CVARS, fua_snap_nolegacy: 3 };
export const SMOOTHED = { fua_csnap_smooth_entities: 2 };
export const CONFIGS = [
  { name: "level3-lan-smoothall", players: 1, observers: 1, serverCvars: AT3,
    clientCvars: SMOOTHED },
  { name: "level3-ping40-smoothall", players: 1, observers: 1, lag: "40", serverCvars: AT3,
    clientCvars: SMOOTHED },
  // [Kaori-Chani] At the default population, where a leaver slides as the runner's log had it.
  { name: "level3-lan-burst", players: 1, observers: 1, serverCvars: AT3, burst: true },
  // [Kaori-Chani] Smoothing the target's second step, so it owes as the leave arrives, the player's
  // own traces kept (cl_clientsidepuffs), inline and on the game thread.
  ...[false, true].map((threaded) => ({ name: `level3-lan-shot${threaded ? "-threaded" : ""}`,
    players: 1, observers: 1, serverCvars: AT3, clientCvars: { ...SMOOTHED, cl_clientsidepuffs: 1 },
    shot: true, threaded }))];

runScenarioIfMain(import.meta.url, () => ({ name: "netposeframe", wad: buildPoseFramePk3(),
  maps: ["MAP01"], configs: CONFIGS, judgeNetplay }), compareNetplay);
