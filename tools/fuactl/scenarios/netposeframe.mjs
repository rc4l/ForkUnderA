// [Kaori-Chani] A walker wandering a pen, walkers a script removes and spawns again in another,
// gunners firing straight missiles down a hall and a Lost Soul charging to and fro down another,
// before threaded clients: exit 0 when no kind's mirror is drawn still on a frame its pose moved,
// the [snap] frame pose lines giving each kind's figures.
//
// usage:  node scenarios/netposeframe.mjs
import { UdmfMap, wad, mapLumps, pk3 } from "../src/udmf.mjs";
import { acsScripts, callSpecial, PCD, SCRIPT } from "../src/acs.mjs";
import { SPECIAL } from "../src/doomnums.mjs";
import { runScenarioIfMain, compareNetplay } from "../src/template.mjs";
import { SNAP_SERVER_CVARS, readEngineLog } from "../src/netplay.mjs";
import * as cap from "../src/capture.mjs";
import { who, result } from "../src/netacs.mjs";

export const WALKER = "ZxPoseWalker", WALKER_ED = 20681, LEAVER = "ZxPoseLeaver";
export const GUNNER = "ZxPoseGunner", GUNNER_ED = 20682, BALL = "ZxPoseBall";
export const CHARGER = "ZxPoseCharger", CHARGER_ED = 20683;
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
// [Kaori-Chani] The leavers' spots, their first TID, and the tics each lives and waits after.
export const LEAVE_SPOTS = [[1408, 128], [1664, 128], [1408, 384], [1664, 384]];
export const LEAVE_TID = 21, LEAVE_LIFE = 70, LEAVE_GAP = 35;
// [Kaori-Chani] The kinds judged, each of which must move on a measured frame.
export const KINDS = ["walker", "missile", "charge", "leave"];
// [Kaori-Chani] fua_snap_stats's window, the windows read after one let pass, and the tic rate.
export const STATS_S = 2, WINDOWS = 3, TICRATE = 35;
// [Kaori-Chani] ACS's Spawn, which stock acs.mjs doesn't name, and its strings.
export const PCD_SPAWN = 149;
export const STRINGS = [LEAVER];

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

Actor ${LEAVER} : ${WALKER}
{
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

// [Kaori-Chani] Run on the server from the map's start: the leavers spawned, left to wander,
// removed, and spawned again after a wait, for good.
export const SCRIPTS = [{ number: 1, type: SCRIPT.OPEN, code: [
  ...LEAVE_SPOTS.flatMap((_, k) => spawnLeaver(k)),
  PCD.DELAYDIRECT, LEAVE_LIFE,
  ...LEAVE_SPOTS.flatMap((_, k) => callSpecial(SPECIAL.Thing_Remove, [LEAVE_TID + k])),
  PCD.DELAYDIRECT, LEAVE_GAP,
  // [Kaori-Chani] Back to the script's first word, which acsScripts places at byte 8.
  PCD.GOTO, 8, PCD.TERMINATE] }];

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
  + String.raw`(\d+) anchored, (\d+) gave up`, "g");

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
    const [frames, moving, still, unsampledFrames, offMean, offMax, visits, unsampled, anchored,
      gaveUp] = n.map(Number);
    const k = pose.kinds[kind] ??= { frames: 0, moving: 0, still: 0, unsampledFrames: 0,
      offSum: 0, offMax: 0, visits: 0, unsampled: 0, anchored: 0, gaveUp: 0 };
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
  }
  return pose;
}

// [Kaori-Chani] A kind's figures: drawn still of moving, the gap, and the fill's anchors given up
// and quiet samples failed.
export function poseCell(kind, k) {
  if (!k) return `${kind} none`;
  const mean = k.frames ? k.offSum / k.frames : 0;
  return `${kind} ${k.still}/${k.moving} moving frames still, off ${mean.toFixed(2)} u (most `
    + `${k.offMax.toFixed(2)}), ${k.unsampledFrames} unsampled frames, at the fills ${k.gaveUp}/`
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
    + `${ms.toFixed(3)} ms a frame; ${[...KINDS, "other"].map((kind) => poseCell(kind,
      pose.kinds[kind])).join("; ")}`;
  return { faults, figures };
}

export async function judgeNetplay(set, label) {
  for (const m of set.clients) {
    await cap.exec(m.c, "fua_client_gamethread 1", { quietMs: 100 });
    await cap.exec(m.c, "cl_capfps 0", { quietMs: 100 });
    await cap.exec(m.c, `fua_snap_stats ${STATS_S}`, { quietMs: 100 });
  }
  // [Kaori-Chani] One window let pass, as the first report covers frames from before the threads.
  await cap.sleep(STATS_S * 1000 + 500);
  const from = new Map(set.clients.map((m) => [m, readEngineLog(m.inst).length]));
  await cap.sleep(STATS_S * 1000 * WINDOWS);
  const faults = [], figures = [];
  for (const m of set.clients) {
    const judged = judgePose(readPose(readEngineLog(m.inst).slice(from.get(m))));
    faults.push(...judged.faults.map((f) => `${who(m)}: ${f}`));
    figures.push(`${who(m)}: ${judged.figures}`);
    await cap.exec(m.c, "fua_snap_stats 0", { quietMs: 100 });
    await cap.exec(m.c, "fua_client_gamethread 0", { quietMs: 100 });
  }
  const res = result(label, faults, "no mirror drawn still on a frame its pose moved");
  return { ...res, line: `${res.line} | ${figures.join(" || ")}` };
}

// [Kaori-Chani] Level 3, a player and an observer, on LAN and at 40 ms.
const AT3 = { ...SNAP_SERVER_CVARS, fua_snap_nolegacy: 3 };
export const CONFIGS = [{ name: "level3-lan", players: 1, observers: 1, serverCvars: AT3 },
  { name: "level3-ping40", players: 1, observers: 1, lag: "40", serverCvars: AT3 }];

runScenarioIfMain(import.meta.url, () => ({ name: "netposeframe", wad: buildPoseFramePk3(),
  maps: ["MAP01"], configs: CONFIGS, judgeNetplay }), compareNetplay);
