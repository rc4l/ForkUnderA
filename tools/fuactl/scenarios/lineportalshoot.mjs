// [Doruk-Aksoy] What goes through interactive line portals besides the movers: bullets, rails and their trails, punches, aim, bullet missiles, noise and things made beside an actor, each where UZDoom has it, and no sight.
// Ours alone: a punch through a portal turns the player to the target as they see it, where UZDoom's turns them the way the punch flew on the far side, its spread included.
//
// usage:  node scenarios/lineportalshoot.mjs [port]
import fs from "node:fs";
import path from "node:path";
import { UdmfMap, wad, mapLumps } from "../src/udmf.mjs";
import { AcsScript, ACSF, acsScripts, callFunc, callSpecial, PCD, SCRIPT } from "../src/acs.mjs";
import { SPECIAL } from "../src/doomnums.mjs";
import { compareEachLaunch, runScenarioIfMain } from "../src/template.mjs";
import { runUzdoomBeside } from "../src/uzdoom.mjs";
import { tempDir } from "../src/tempdir.mjs";
import * as cap from "../src/capture.mjs";

const FIX = 65536;
export const FAR_X = 4000, LANE_STEP = 1024, ROOM = 768, GATE_X = 512, MIDDLE = 384, SETTLED = 50, PHASE = 60, TICS = 2 * PHASE + 20;
const AREA = { heightfloor: 0, heightceiling: 256, texturefloor: "FLOOR4_8", textureceiling: "CEIL3_5", lightlevel: 192 };
const WALL = () => ({ side: { texturemiddle: "STARTAN2" } });
const EDGE = { texturetop: "STARTAN2", texturebottom: "STARTAN2" };
const DUMMY = 20100, POST = 20101, SLEEPER = 20102, GUN = 20110, PLAYER1 = 1, PLAYER_TID = 80;

// [Doruk-Aksoy] Far lines by the way they turn a shot going east, as offsets into the far room.
const TURNS = {
  none: [[128, 256], [128, 512]],
  left: [[512, 128], [256, 128]],
  half: [[640, 512], [640, 256]],
  odd: [[416, 128], [160, 224]],
};

// [Doruk-Aksoy] A far room's point this far past the portal and this far to the left of the way the shot came in.
export function farPoint(turn, along, left) {
  const [[x1, y1], [x2, y2]] = TURNS[turn];
  const size = Math.hypot(x2 - x1, y2 - y1), nx = (y2 - y1) / size, ny = -(x2 - x1) / size;
  return [(x1 + x2) / 2 + nx * along - ny * left, (y1 + y2) / 2 + ny * along + nx * left];
}

const BULLET = (flags, extra = "") => `A_CustomBulletAttack(0, 0, 1, 40, "FuaPuff", 0, ${flags}${extra})`;
const AIMFACING = 1 | 2 | 16, LEVEL = AIMFACING | 8;
const RAIL = (offset, trail = '""') => `A_CustomRailgun(30, ${offset}, "none", "none", 1, 0, 0, "FuaPuff", 0, 0, 0, 0, 4.0, 0, ${trail})`;

// [Doruk-Aksoy] Each lane: what its gun does, where it stands and looks, the portal, the dummies past it by [along, left, height], whether each is hurt, and where its marks land: [along, left], or `spot` in the room's own place.
export const LANES = [
  { name: "straight", fire: BULLET(LEVEL), turn: "none", mark: [636, 0] },
  { name: "left", fire: BULLET(LEVEL), turn: "left", left: 20, mark: [636, 20] },
  { name: "half", fire: BULLET(LEVEL), turn: "half", dummies: [[200, 12, 0]], hurt: [40] },
  { name: "odd", fire: BULLET(LEVEL), turn: "odd", dummies: [[160, 10, 0]], hurt: [40] },
  { name: "aimed", fire: BULLET(AIMFACING), turn: "left", dummies: [[128, 0, 120]], post: true, hurt: [40] },
  // [Doruk-Aksoy] UZDoom's shot then misses every wall past it.
  { name: "blocking", fire: BULLET(LEVEL), turn: "none", line: { blockeverything: true }, mark: [636, 0], oursOnly: true },
  // [Doruk-Aksoy] A portal on a one-sided line is only seen through.
  { name: "onesided", fire: BULLET(LEVEL), turn: "left", oneSided: true, mark: { spot: [508, MIDDLE] } },
  { name: "ledge", fire: BULLET(LEVEL), turn: "none", ledge: 64, mark: { spot: [508, MIDDLE] } },
  { name: "behind", fire: BULLET(LEVEL), turn: "none", from: 640, angle: 180, mark: { spot: [4, MIDDLE] } },
  { name: "retargeted", fire: BULLET(LEVEL), turn: "left", retarget: "half", mark: [636, 0], markTurn: "half" },
  { name: "chained", fire: BULLET(LEVEL), turn: "left", chain: true, mark: { spot: [FAR_X + ROOM - 4, 528] } },
  { name: "missile", fire: BULLET(LEVEL, ', AAPTR_TARGET, "FuaShot", 32, 0'), turn: "left", marks: 2, velocity: [10, 0] },
  // [Doruk-Aksoy] From a place where no bit of its trail falls on the portal and the trail's length rounds the same in both engines.
  { name: "rail", fire: RAIL(0, '"FuaBit"'), turn: "left", from: MIDDLE + 3, dummies: [[100, 0, 0], [180, 8, 0]], hurt: [30, 30], trail: true },
  { name: "railbeside", fire: RAIL(40), turn: "none", from: 500, angle: 90, mark: [28, 380] },
  { name: "item", fire: 'A_SpawnItemEx("FuaMark", 48, 0, 0)', turn: "left", from: 490, mark: [26, 0] },
  { name: "sideways", fire: 'A_CustomMissile("FuaShot", 32, 40, 0, 2)', turn: "none", from: 490, angle: 90, velocity: [0, 10] },
  { name: "warp", fire: "A_Warp(AAPTR_DEFAULT, 48, 0, 0)\n\t\tPOSS A 1 ACS_ExecuteAlways(2, 0, 1)", turn: "left", from: 490, mark: [26, 0] },
  // [Doruk-Aksoy] A noise by the player wakes the first one's sleeper through the portal; the other sleeps past a portal that is only seen through.
  { name: "punch", player: true, turn: "none", dummies: [[40, 6, 0]], sleepers: true },
  { name: "punchturned", player: true, turn: "left", dummies: [[60, 8, 0]], oursOnly: true },
];
export const laneIndex = (name) => LANES.findIndex((l) => l.name === name);
const laneY = (i) => i * LANE_STEP;
const dummyTid = (i, k) => 300 + 4 * i + k, gunTid = (i) => 200 + i;
const originId = (i) => 1000 + 8 * i, destId = (i, k = 0) => 1001 + 8 * i + k;
const PLAYER_BEFORE = 24;

const actor = (name, number, body, states) => `actor ${name}${number ? ` ${number}` : ""}\n{\n${body}\tStates\n\t{\n${states}\t}\n}\n`;
// [Doruk-Aksoy] It stays a few tics, since a script reads its activator a tic later.
const LOGGED = (sprite) => `\tSpawn:\n\t\tTNT1 A 1\n\t\t${sprite} A 1 ACS_ExecuteAlways(2, 0, 1)\n\t\t${sprite} A 4\n\t\tStop\n`;
export function buildDecorate() {
  return [
    actor("FuaPuff", 0, "\t+NOBLOCKMAP\n\t+NOGRAVITY\n\t+ALWAYSPUFF\n\t+PUFFONACTORS\n", LOGGED("PUFF")),
    actor("FuaMark", 0, "\t+NOGRAVITY\n", LOGGED("PUFF")),
    actor("FuaBit", 0, "\t+NOBLOCKMAP\n\t+NOGRAVITY\n", "\tSpawn:\n\t\tTNT1 A 1\n\t\tPUFF A 1 ACS_ExecuteAlways(2, 0, 2)\n\t\tPUFF A 4\n\t\tStop\n"),
    actor("FuaShot", 0, "\tRadius 6\n\tHeight 8\n\tSpeed 10\n\tProjectile\n", "\tSpawn:\n\t\tBAL1 A 1\n\t\tBAL1 A 1 ACS_ExecuteAlways(2, 0, 1)\n\t\tBAL1 A -1\n\t\tStop\n\tDeath:\n\t\tBAL1 C 1\n\t\tStop\n"),
    actor("FuaDummy", DUMMY, "\tHealth 1000\n\tRadius 20\n\tHeight 56\n\tMass 100\n\t+SOLID\n\t+SHOOTABLE\n\t+NOBLOOD\n\t+NOGRAVITY\n", "\tSpawn:\n\t\tPLAY A -1\n\t\tStop\n"),
    `actor FuaPost : FuaDummy ${POST}\n{\n\t+DONTTHRUST\n}\n`,
    actor("FuaSleeper", SLEEPER, "\tHealth 1000\n\tRadius 20\n\tHeight 56\n\t+SOLID\n\t+SHOOTABLE\n", "\tSpawn:\n\t\tPOSS A 4 A_Look\n\t\tLoop\n\tSee:\n\t\tPOSS A 1\n\t\tPOSS A 1 ACS_ExecuteAlways(2, 0, 3)\n\t\tPOSS A -1\n\t\tStop\n"),
    // [Doruk-Aksoy] One tic first, since a map draws how long its things' first states last.
    ...LANES.map((lane, i) => (lane.player ? "" : actor(`FuaGun${i}`, GUN + i, "\tRadius 16\n\tHeight 56\n\t+NOGRAVITY\n", `\tSpawn:\n\t\tPOSS A 1\n\t\tPOSS A 10\n\t\tPOSS A 1 ${lane.fire}\n\t\tPOSS A -1\n\t\tStop\n`))),
    // [Doruk-Aksoy] It punches by itself, so no key has to come at the same tic in both engines.
    `actor FuaFist : Weapon\n{\n\tWeapon.SelectionOrder 1\n\tStates\n\t{\n\tReady:\n\t\tPUNG A 9\n\t\tPUNG B 1 A_CustomPunch(1, 1, 0, "FuaPuff", 128)\n\t\tLoop\n\tDeselect:\n\t\tPUNG A 1 A_Lower\n\t\tLoop\n\tSelect:\n\t\tPUNG A 1 A_Raise\n\t\tLoop\n\tFire:\n\t\tPUNG A 1\n\t\tGoto Ready\n\t}\n}\n`,
    `actor FuaPlayer : DoomPlayer\n{\n\tPlayer.DisplayName "Fua"\n\tPlayer.StartItem "FuaFist"\n}\n`,
  ].join("");
}
const MAPINFO = `gameinfo\n{\n\tplayerclasses = "FuaPlayer"\n}\nmap MAP01 "Shots"\n{\n}\n`;

function addLane(m, i, lane) {
  const y = laneY(i), portal = { special: SPECIAL.Line_SetPortal, id: originId(i), arg0: destId(i), arg1: originId(i), arg2: 2, arg3: 0, ...lane.line };
  const split = lane.oneSided || lane.ledge !== undefined;
  const near = split ? m.sector(AREA) : m.room(0, y, ROOM, y + ROOM, AREA, WALL);
  // [Doruk-Aksoy] Down the page, so its front looks west to what comes.
  const gate = [GATE_X, y + 512, GATE_X, y + 256];
  if (split) {
    const wall = WALL().side;
    for (const e of [[GATE_X, y, 0, y], [0, y, 0, y + ROOM], [0, y + ROOM, GATE_X, y + ROOM], [GATE_X, y + ROOM, GATE_X, y + 512], [GATE_X, y + 256, GATE_X, y]]) m.wall(...e, near, wall);
    if (lane.oneSided) m.wall(...gate, near, wall, portal);
    else {
      const high = m.sector({ ...AREA, heightfloor: lane.ledge });
      m.opening(...gate, near, high, EDGE, EDGE, portal);
      for (const e of [[GATE_X, y + 256, GATE_X, y + 512], [GATE_X, y + 512, ROOM, y + 512], [ROOM, y + 512, ROOM, y + 256], [ROOM, y + 256, GATE_X, y + 256]].slice(1)) m.wall(...e, high, wall);
    }
  } else m.opening(...gate, near, near, EDGE, EDGE, portal);
  const away = m.room(FAR_X, y, FAR_X + ROOM, y + ROOM, AREA, WALL);
  const exit = (turn, line) => {
    const [[x1, y1], [x2, y2]] = TURNS[turn];
    m.opening(FAR_X + x1, y + y1, FAR_X + x2, y + y2, away, away, EDGE, EDGE, line);
  };
  // [Doruk-Aksoy] It leads back, as UZDoom asks of an interactive portal.
  exit(lane.turn, { id: destId(i), special: SPECIAL.Line_SetPortal, arg0: originId(i), arg1: destId(i), arg2: 2 });
  if (lane.retarget) exit(lane.retarget, { id: destId(i, 1) });
  if (lane.chain) {
    m.opening(FAR_X + 256, y + 320, FAR_X + 512, y + 320, away, away, EDGE, EDGE, { special: SPECIAL.Line_SetPortal, id: destId(i, 2), arg0: destId(i, 3), arg1: destId(i, 2), arg2: 2 });
    m.opening(FAR_X + 128, y + 400, FAR_X + 128, y + 656, away, away, EDGE, EDGE, { id: destId(i, 3) });
  }
  const put = (along, left, rest) => {
    const [x, py] = farPoint(lane.turn, along, left);
    m.thing({ x: FAR_X + Math.round(x), y: y + Math.round(py), angle: 0, ...rest });
  };
  (lane.dummies ?? []).forEach(([along, left, height], k) => put(along, left, { height, type: lane.player || lane.post ? POST : DUMMY, id: dummyTid(i, k) }));
  if (lane.sleepers) {
    put(200, 150, { type: SLEEPER });
    const seen = m.room(FAR_X + LANE_STEP, y, FAR_X + LANE_STEP + ROOM, y + ROOM, AREA, WALL);
    m.opening(128, y + 740, 384, y + 740, near, near, EDGE, EDGE, { special: SPECIAL.Line_SetPortal, id: originId(i) + 6, arg0: originId(i) + 7, arg1: originId(i) + 6, arg2: 0 });
    m.opening(FAR_X + LANE_STEP + 128, y + 256, FAR_X + LANE_STEP + 128, y + 512, seen, seen, EDGE, EDGE, { id: originId(i) + 7 });
    m.thing({ x: FAR_X + LANE_STEP + 400, y: y + 600, angle: 0, type: SLEEPER });
  }
  if (!lane.player) m.thing({ x: lane.from ?? MIDDLE, y: y + MIDDLE + (lane.left ?? 0), angle: lane.angle ?? 0, type: GUN + i, id: gunTid(i) });
}

// [Doruk-Aksoy] Rows are a kind and the activator's or an actor's place, facing, speed and health; kinds 1 a mark, 2 a trail's bit, 3 a sleeper woken, 4 a dummy at the end, 5 the player, 6 a sight.
export const STRINGS = ["portalshoot ", " "];
const number = (words) => [...words, PCD.PRINTNUMBER, PCD.PUSHNUMBER, 1, PCD.PRINTSTRING];
const HEALTH = 0;
const row = (kind, which, tid) => {
  const of = [PCD.PUSHNUMBER, tid];
  return [PCD.BEGINPRINT, PCD.PUSHNUMBER, 0, PCD.PRINTSTRING, ...[kind, [PCD.PUSHNUMBER, which], [...of, PCD.GETACTORX], [...of, PCD.GETACTORY], [...of, PCD.GETACTORZ], [...of, PCD.GETACTORANGLE],
    callFunc(ACSF.GetActorVelX, [tid]), callFunc(ACSF.GetActorVelY, [tid]), [...of, PCD.PUSHNUMBER, HEALTH, PCD.GETACTORPROPERTY]].flatMap(number), PCD.ENDLOG];
};
const sight = (which, from, to) => [PCD.BEGINPRINT, PCD.PUSHNUMBER, 0, PCD.PRINTSTRING,
  ...[[PCD.PUSHNUMBER, 6], [PCD.PUSHNUMBER, which], callFunc(ACSF.CheckSight, [from, to, 0]), ...Array(6).fill([PCD.PUSHNUMBER, 0])].flatMap(number), PCD.ENDLOG];

export function buildScript() {
  const s = new AcsScript();
  LANES.forEach((lane, i) => { if (lane.retarget) s.emit(...callSpecial(SPECIAL.Line_SetPortalTarget, [originId(i), destId(i, 1)])); });
  s.emit(PCD.DELAYDIRECT, SETTLED);
  LANES.forEach((lane, i) => (lane.dummies ?? []).forEach((_, k) => s.emit(...row([PCD.PUSHNUMBER, 4], 10 * i + k, dummyTid(i, k)))));
  const rail = laneIndex("rail");
  s.emit(...sight(0, gunTid(rail), dummyTid(rail, 0)), ...sight(1, dummyTid(rail, 0), dummyTid(rail, 1)));
  // [Doruk-Aksoy] The dummy is what is heard, since a launch's notarget keeps the player from being.
  s.emit(...callSpecial(SPECIAL.NoiseAlert, [dummyTid(laneIndex("punch"), 0), PLAYER_TID]));
  s.emit(PCD.DELAYDIRECT, PHASE - SETTLED, ...row([PCD.PUSHNUMBER, 5], 0, PLAYER_TID));
  s.emit(PCD.PUSHNUMBER, PLAYER_TID, PCD.PUSHNUMBER, (GATE_X - PLAYER_BEFORE) * FIX, PCD.PUSHNUMBER, (laneY(laneIndex("punchturned")) + MIDDLE) * FIX, PCD.PUSHNUMBER, 0, PCD.PUSHNUMBER, 0, PCD.SETACTORPOSITION, PCD.DROP);
  s.emit(PCD.PUSHNUMBER, PLAYER_TID, PCD.PUSHNUMBER, 0, PCD.SETACTORANGLE, PCD.DELAYDIRECT, PHASE, ...row([PCD.PUSHNUMBER, 5], 1, PLAYER_TID), PCD.TERMINATE);
  return s.words();
}

export function buildShootWad() {
  const m = new UdmfMap();
  LANES.forEach((lane, i) => addLane(m, i, lane));
  m.thing({ x: GATE_X - PLAYER_BEFORE, y: laneY(laneIndex("punch")) + MIDDLE, angle: 0, type: PLAYER1 });
  const behavior = acsScripts([
    { code: buildScript(), type: SCRIPT.OPEN, number: 1 },
    { code: [...row([PCD.PUSHSCRIPTVAR, 0], 0, 0), PCD.TERMINATE], type: SCRIPT.CLOSED, number: 2, args: 1 },
    { code: [...callSpecial(SPECIAL.Thing_ChangeTID, [0, PLAYER_TID]), PCD.TERMINATE], type: SCRIPT.ENTER, number: 3 },
  ], STRINGS);
  return wad([{ name: "DECORATE", data: buildDecorate() }, { name: "MAPINFO", data: MAPINFO }, ...mapLumps("MAP01", m, { behavior })]);
}

// [Doruk-Aksoy] A log's rows, each lane's in the order of their places, since the engines run things in their own order.
export function readLog(log) {
  const run = { lanes: LANES.map(() => ({ marks: [], bits: [], woken: [], dummies: [] })), player: [], sight: [] };
  for (const [, text] of String(log).matchAll(/portalshoot ((?:-?\d+ ?)+)/g)) {
    const [kind, which, x, y, z, angle, vx, vy, health] = text.trim().split(/\s+/).map(Number);
    if (kind === 6) { run.sight[which] = x; continue; }
    const r = { x: x / FIX, y: y / FIX, z: z / FIX, angle: ((angle / FIX) * 360 + 360) % 360, vx: vx / FIX, vy: vy / FIX, health };
    const lane = Math.floor(r.y / LANE_STEP), into = run.lanes[lane];
    if (into) r.y -= laneY(lane);
    if (kind === 5) run.player[which] = r;
    else if (kind === 4) run.lanes[Math.floor(which / 10)].dummies[which % 10] = r;
    else if (into) into[{ 1: "marks", 2: "bits", 3: "woken" }[kind]].push(r);
  }
  for (const lane of run.lanes) for (const k of ["marks", "bits"]) lane[k].sort((a, b) => Math.round(8 * (a.x - b.x)) || a.y - b.y);
  return run;
}

// [Doruk-Aksoy] The angle a punch leaves the player at: toward the dummy as they see it through the portal.
export function punchAngle(lane) {
  const [along, left] = lane.dummies[0];
  return (Math.atan2(left, along + PLAYER_BEFORE) * 180) / Math.PI;
}

const turnApart = (a, b) => Math.min(Math.abs(a - b), 360 - Math.abs(a - b));
const PLACE = 1, PUNCH_ANGLE = 1;
export function judgeOurs(run) {
  const faults = [];
  LANES.forEach((lane, i) => {
    const got = run.lanes[i], say = (t) => faults.push(`${lane.name}: ${t}`);
    if (lane.mark) {
      const want = lane.mark.spot ?? farPoint(lane.markTurn ?? lane.turn, ...lane.mark).map((v, k) => v + (k ? 0 : FAR_X));
      const first = got.marks[0];
      if (got.marks.length !== 1) say(`${got.marks.length} marks, not 1`);
      else if (Math.hypot(first.x - want[0], first.y - want[1]) > PLACE) say(`landed at (${first.x.toFixed(1)}, ${first.y.toFixed(1)}), not (${want.map((v) => v.toFixed(1)).join(", ")})`);
    }
    (lane.hurt ?? []).forEach((by, k) => {
      const d = got.dummies[k];
      if (!d || d.health !== 1000 - by) say(`dummy ${k} was hurt by ${d ? 1000 - d.health : "nothing logged"}, not ${by}`);
    });
    if (lane.velocity && !got.marks.some((r) => Math.hypot(r.vx - lane.velocity[0], r.vy - lane.velocity[1]) < 0.01)) say(`no missile flew at (${lane.velocity.join(", ")})`);
    if (lane.trail && !(got.bits.some((r) => r.x < GATE_X) && got.bits.some((r) => r.x > FAR_X))) say("the rail's trail isn't on both sides");
  });
  const woken = run.lanes[laneIndex("punch")].woken;
  if (woken.length !== 1 || woken[0].x > FAR_X + ROOM) faults.push(`punch: ${woken.length} sleepers woken, not only the one past the interactive portal`);
  ["punch", "punchturned"].forEach((name, k) => {
    const want = punchAngle(LANES[laneIndex(name)]), p = run.player[k];
    if (!p || turnApart(p.angle, want) > PUNCH_ANGLE) faults.push(`${name}: the player faces ${p ? p.angle.toFixed(1) : "nothing logged"}, not ${want.toFixed(1)}`);
  });
  if (run.sight[0] !== 0 || run.sight[1] !== 1) faults.push(`sight is ${run.sight[0]} through the portal and ${run.sight[1]} past it, not 0 and 1`);
  return faults;
}

const NEAR_ENOUGH = { x: 0.1, y: 0.1, z: 0.1, vx: 0.02, vy: 0.02, health: 0, angle: 0.1 };
// [Doruk-Aksoy] Ours stand a shot's puff a unit further off the wall than UZDoom, and a rail's ten units off an actor, its height drawn by chance and its trail four units higher, portal or not.
const nearEnough = (lane, kind) => ({ ...NEAR_ENOUGH, ...(kind === "marks" ? { x: 1.5, y: 1.5 } : {}), ...(lane.name.startsWith("rail") && kind !== "dummies" ? { x: 12, y: 12, z: 12 } : {}) });
const differs = (a, b, near) => Object.keys(near).filter((k) => (k === "angle" ? turnApart(a[k], b[k]) : Math.abs(a[k] - b[k])) > near[k]);
// [Doruk-Aksoy] Every row of both runs side by side, but for the lanes ours alone gets right.
export function judgeAgainst(ours, theirs) {
  const faults = [];
  LANES.forEach((lane, i) => {
    if (lane.oursOnly) return;
    // [Doruk-Aksoy] A punch's own puffs scatter by chance, so that lane is held to its dummy, its sleepers and the player.
    for (const k of lane.player ? ["dummies", "woken"] : ["marks", "bits", "dummies"]) {
      const a = ours.lanes[i][k], b = theirs.lanes[i][k];
      if (a.length !== b.length) { faults.push(`${lane.name}: ${a.length} ${k}, where UZDoom has ${b.length}`); continue; }
      const near = nearEnough(lane, k), n = a.findIndex((r, j) => differs(lane.player ? { ...r, health: b[j].health } : r, b[j], near).length);
      if (n >= 0) faults.push(`${lane.name}: ${k} ${n} parts from UZDoom, ${differs(a[n], b[n], near).map((key) => `${key} ${a[n][key].toFixed(3)} not ${b[n][key].toFixed(3)}`).join(", ")}`);
    }
  });
  if (!theirs.player[0]) return ["UZDoom logged no player"];
  if (String(ours.sight) !== String(theirs.sight)) faults.push(`sight is ${ours.sight} where UZDoom's is ${theirs.sight}`);
  return faults;
}

export function result(label, faults) {
  return { line: `${faults.length ? "FAIL" : "PASS"} ${label}: ${faults.join("; ") || `${LANES.length} lanes shot, aimed, sounded and spawned through their portals as they should`}`, failed: faults.length ? 1 : 0 };
}

export async function uzdoomRun(data, run = runUzdoomBeside) {
  const dir = tempDir("lineportalshoot-uz-"), file = path.join(dir, "lineportalshoot.wad");
  fs.writeFileSync(file, data);
  return readLog(await run({ pk3: file, map: "MAP01", chain: `wait ${TICS + 20};quit`, dir: path.join(dir, "run"), backend: "gl" }));
}

export async function judgeLaunch(c, inst, label, files = {}, { theirs = () => uzdoomRun(buildShootWad()), read = (f) => fs.readFileSync(f, "latin1"), waitTics = cap.waitTics } = {}) {
  await waitTics(c, TICS + 20);
  const ours = readLog(read(inst.log));
  return result(label, [...judgeOurs(ours), ...judgeAgainst(ours, await theirs())]);
}

runScenarioIfMain(import.meta.url, () => ({ name: "lineportalshoot", wad: buildShootWad(), maps: ["MAP01"], sides: [{ name: "vk" }], judgeLaunch }), compareEachLaunch);
