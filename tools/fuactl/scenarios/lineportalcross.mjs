// [Doruk-Aksoy] Things sent through teleport line portals, UZDoom against ours: exit 0 when a mover, a missile, a walking monster and a player's use come out where UZDoom's do, tic by tic, turned and raised alike, and stop where it stops them.
// Ours alone: a fast projectile through a turned portal keeps to its new course, where UZDoom's steps go on the old way.
//
// usage:  node scenarios/lineportalcross.mjs [port]
import fs from "node:fs";
import path from "node:path";
import { UdmfMap, wad, mapLumps } from "../src/udmf.mjs";
import { AcsScript, ACSF, acsScripts, callFunc, callSpecial, PCD, SCRIPT } from "../src/acs.mjs";
import { THING, SPECIAL } from "../src/doomnums.mjs";
import { compareEachLaunch, runScenarioIfMain } from "../src/template.mjs";
import { runUzdoomBeside } from "../src/uzdoom.mjs";
import { tempDir } from "../src/tempdir.mjs";
import * as cap from "../src/capture.mjs";

const FIX = 65536;
export const FAR_X = 4000, LANE_STEP = 1024, TICS = 70, START_DELAY = 5;
const NEAR_ROOM = { heightfloor: 0, heightceiling: 256, texturefloor: "FLOOR4_8", textureceiling: "CEIL3_5", lightlevel: 192 };
const WALL = () => ({ side: { texturemiddle: "STARTAN2" } });
const EDGE = { texturetop: "STARTAN2", texturebottom: "STARTAN2" };
const ROLLER = 20001, SHOT = 20002, WALKER = 20003, FAST = 20004, FALLER = 20005, PLAYER1 = 1;

// [Doruk-Aksoy] States that hold one frame, and another once dead.
const still = (spawn, death) => `	States
	{
	Spawn:
		${spawn} -1
		Stop
${death ? `	Death:
		${death} -1
		Stop
` : ""}	}
`;

export const DECORATE = `
actor FuaRoller ${ROLLER}
{
	Radius 16
	Height 32
	+SOLID
	+NOGRAVITY
	+NOFRICTION
	+DROPOFF
${still("PLAY A")}}
actor FuaFaller : FuaRoller ${FALLER}
{
	-NOGRAVITY
}
actor FuaShot ${SHOT}
{
	Radius 6
	Height 8
	Projectile
${still("BAL1 A", "BAL1 C")}}
actor FuaFast : FastProjectile ${FAST}
{
	Radius 6
	Height 8
	Projectile
${still("BAL1 A", "BAL1 C")}}
actor FuaWalker ${WALKER}
{
	Monster
	Radius 20
	Height 56
	Speed 8
	States
	{
	Spawn:
		POSS A 4 A_Look
		Loop
	See:
		POSS A 4 A_Chase("", "")
		Loop
	}
}
`;

// [Doruk-Aksoy] Far lines by the way they turn a mover going east, as offsets into the far room.
const TURNS = {
  none: [[128, 256], [128, 512]],
  left: [[512, 128], [256, 128]],
  half: [[640, 512], [640, 256]],
  odd: [[416, 128], [160, 224]],
};
const FAR_CORNER = 768;

// [Doruk-Aksoy] Each lane: what is sent, its velocity, the portal it meets at x 512, and whether it should get through (`sides` ours alone where UZDoom's own is wrong).
export const LANES = [
  { name: "straight", type: ROLLER, vel: [12, 0, 0], turn: "none", through: true },
  { name: "left", type: ROLLER, vel: [12, 2, 0], turn: "left", through: true },
  { name: "half", type: ROLLER, vel: [12, -3, 0], turn: "half", through: true },
  { name: "odd", type: ROLLER, vel: [12, 1, 0], turn: "odd", through: true },
  { name: "quick", type: ROLLER, vel: [100, 6, 0], turn: "left", through: true },
  { name: "raised", type: ROLLER, vel: [12, 0, 1], turn: "none", align: 1, far: { heightfloor: 64 }, through: true },
  { name: "hung", type: ROLLER, vel: [12, 0, 0], turn: "left", align: 2, far: { heightceiling: 160 }, z: 150, through: true },
  { name: "falling", type: FALLER, vel: [12, 0, 4], turn: "left", far: { heightfloor: -64 }, through: true },
  { name: "step", type: FALLER, vel: [12, 0, 0], turn: "none", far: { heightfloor: 16 }, through: true },
  { name: "ledge", type: FALLER, vel: [12, 0, 0], turn: "none", far: { heightfloor: 64 }, through: false },
  { name: "low", type: ROLLER, vel: [12, 0, 0], turn: "none", far: { heightceiling: 24 }, through: false },
  { name: "pillar", type: ROLLER, vel: [12, 0, 0], turn: "none", pillar: [160, 384], through: false },
  { name: "shot", type: SHOT, vel: [20, 3, 0], turn: "left", through: true },
  { name: "fast", type: FAST, vel: [120, 0, 0], turn: "none", through: true },
  { name: "fastturned", type: FAST, vel: [120, 0, 0], turn: "left", through: true, oursOnly: true },
  { name: "walker", type: WALKER, goal: true, from: 440, turn: "none", through: true, oursOnly: true },
  { name: "visual", type: ROLLER, vel: [12, 0, 0], turn: "none", kind: 0, through: false },
  { name: "behind", type: ROLLER, vel: [-12, 0, 0], from: 700, turn: "none", through: false },
];
const laneY = (i) => i * LANE_STEP;
export const tidOf = (i) => 100 + i;
const GOAL_TID = 90;
const originId = (i) => 300 + 2 * i, destId = (i) => 301 + 2 * i;

function addLane(m, i, { turn, far = {}, kind = 1, align = 0 }) {
  const y = laneY(i);
  const near = m.room(0, y, 768, y + 768, NEAR_ROOM, WALL);
  // [Doruk-Aksoy] Down the page, so its front looks west to what comes.
  m.opening(512, y + 512, 512, y + 256, near, near, EDGE, EDGE, { special: SPECIAL.Line_SetPortal, id: originId(i), arg0: destId(i), arg1: originId(i), arg2: kind, arg3: align });
  const away = m.room(FAR_X, y, FAR_X + FAR_CORNER, y + FAR_CORNER, { ...NEAR_ROOM, ...far }, WALL);
  const [[x1, y1], [x2, y2]] = TURNS[turn];
  m.opening(FAR_X + x1, y + y1, FAR_X + x2, y + y2, away, away, EDGE, EDGE, { id: destId(i) });
}

export const STRINGS = ["portalcross ", " ", "portaluse "];
export const USE_SCRIPT = 2;
const text = (i) => [PCD.PUSHNUMBER, i, PCD.PRINTSTRING];
const number = (words) => [...words, PCD.PRINTNUMBER];

// [Doruk-Aksoy] Each tic, a line a lane: its number, the tic, the place, the facing and the velocity.
export function buildScript() {
  const s = new AcsScript();
  s.emit(PCD.DELAYDIRECT, START_DELAY);
  LANES.forEach((lane, i) => {
    if (lane.goal) s.emit(...callSpecial(SPECIAL.Thing_SetGoal, [tidOf(i), GOAL_TID, 0, 1]));
    else s.emit(...callFunc(ACSF.SetActorVelocity, [tidOf(i), ...lane.vel.map((v) => v * FIX), 0, 0]), PCD.DROP);
  });
  for (let t = 0; t < TICS; t++) {
    LANES.forEach((lane, i) => {
      const tid = [PCD.PUSHNUMBER, tidOf(i)];
      const reads = [[PCD.PUSHNUMBER, i], [PCD.PUSHNUMBER, t], [...tid, PCD.GETACTORX], [...tid, PCD.GETACTORY], [...tid, PCD.GETACTORZ], [...tid, PCD.GETACTORANGLE],
        callFunc(ACSF.GetActorVelX, [tidOf(i)]), callFunc(ACSF.GetActorVelY, [tidOf(i)]), callFunc(ACSF.GetActorVelZ, [tidOf(i)])];
      s.emit(PCD.BEGINPRINT, ...text(0), ...reads.flatMap((r) => [...number(r), ...text(1)]), PCD.ENDLOG);
    });
    s.emit(PCD.DELAYDIRECT, 1);
  }
  s.emit(PCD.TERMINATE);
  return s.words();
}

// [Doruk-Aksoy] The player's lane: 24 from the portal, whose far line, turned left, has a use line's wall 24 past it.
export const USER_LANE = LANES.length;
export function buildCrossWad() {
  const m = new UdmfMap();
  LANES.forEach((lane, i) => {
    addLane(m, i, lane);
    const y = laneY(i);
    m.thing({ x: lane.from ?? 256, y: y + 384, height: lane.type === FALLER || lane.goal ? 0 : lane.z ?? 40, angle: lane.goal ? 0 : 30, type: lane.type, id: tidOf(i) });
    if (lane.goal) m.thing({ x: 720, y: y + 384, angle: 0, type: THING.PatrolPoint, id: GOAL_TID });
    if (lane.pillar) m.thing({ x: FAR_X + lane.pillar[0], y: y + lane.pillar[1], angle: 0, type: THING.TechPillar });
  });
  addLane(m, USER_LANE, { turn: "left", far: { heightfloor: 32, heightceiling: 200 }, align: 1 });
  const y = laneY(USER_LANE), away = m.sectors.length - 1;
  const [x0, y0, x1, y1] = [FAR_X + 256, y + 152, FAR_X + 512, y + 160], side = { texturemiddle: "STARTAN2" };
  m.wall(x0, y0, x1, y0, away, { texturemiddle: "SW1COMP" }, { special: SPECIAL.ACS_ExecuteAlways, arg0: USE_SCRIPT, playeruse: true, repeatspecial: true, checkswitchrange: true });
  m.wall(x1, y0, x1, y1, away, side);
  m.wall(x1, y1, x0, y1, away, side);
  m.wall(x0, y1, x0, y0, away, side);
  m.thing({ x: 488, y: y + 384, angle: 0, type: PLAYER1 });
  const behavior = acsScripts([
    { code: buildScript(), type: SCRIPT.OPEN, number: 1 },
    { code: [PCD.BEGINPRINT, ...text(2), ...number([PCD.PUSHNUMBER, 1]), PCD.ENDLOG, PCD.TERMINATE], type: SCRIPT.CLOSED, number: USE_SCRIPT },
  ], STRINGS);
  return wad([{ name: "DECORATE", data: DECORATE }, ...mapLumps("MAP01", m, { behavior })]);
}

// [Doruk-Aksoy] A log's rows by lane and tic, and how often the use line answered.
export function readLog(log) {
  const lanes = LANES.map(() => []);
  for (const [, row] of String(log).matchAll(/portalcross ((?:-?\d+ ?)+)/g)) {
    const [lane, tic, x, y, z, angle, vx, vy, vz] = row.trim().split(/\s+/).map(Number);
    if (lanes[lane]) lanes[lane][tic] = { x: x / FIX, y: y / FIX, z: z / FIX, angle: ((angle / FIX) * 360 + 360) % 360, vx: vx / FIX, vy: vy / FIX, vz: vz / FIX };
  }
  return { lanes, uses: String(log).split("portaluse 1").length - 1 };
}

const isFar = (row) => row.x >= FAR_X - 64;
// [Doruk-Aksoy] Positions and speeds in map units, facings in degrees.
export const NEAR_ENOUGH = { x: 0.05, y: 0.05, z: 0.05, angle: 0.05, vx: 0.01, vy: 0.01, vz: 0.01 };
const apart = (key, a, b) => (key === "angle" ? Math.min(Math.abs(a - b), 360 - Math.abs(a - b)) : Math.abs(a - b));

// [Doruk-Aksoy] The first tic two runs of a lane part, theirs read `shift` tics on, since the engines run a map's scripts on either side of its things.
export function firstDifference(ours, theirs, shift) {
  for (let t = 0; t < TICS; t++) {
    const a = ours[t], b = theirs[t + shift];
    if (!a || !b) continue;
    const keys = Object.keys(NEAR_ENOUGH).filter((k) => apart(k, a[k], b[k]) > NEAR_ENOUGH[k]);
    if (keys.length) return { tic: t, text: keys.map((k) => `${k} ${a[k].toFixed(3)} not ${b[k].toFixed(3)}`).join(", ") };
  }
  return null;
}

export function judgeOurs(run) {
  const faults = [];
  LANES.forEach((lane, i) => {
    const rows = run.lanes[i].filter(Boolean);
    if (rows.length !== TICS) return faults.push(`${lane.name}: ${rows.length} of ${TICS} tics logged`);
    const got = rows.some(isFar);
    if (got !== lane.through) faults.push(`${lane.name}: ${got ? "went through" : "never came out"}, at (${rows.at(-1).x.toFixed(1)}, ${(rows.at(-1).y - laneY(i)).toFixed(1)})`);
    if (lane.name === "fastturned") {
      const strayed = rows.filter((r) => isFar(r) && Math.abs(r.x - (FAR_X + 384)) > 0.5);
      if (strayed.length) faults.push(`fastturned: off its new course at x ${strayed[0].x.toFixed(1)}`);
    }
    if (lane.goal && got) {
      const out = rows.find(isFar);
      if (Math.abs(out.y - laneY(i) - 384) > 1) faults.push(`${lane.name}: came out at y ${(out.y - laneY(i)).toFixed(1)}, not 384`);
    }
  });
  if (!run.uses) faults.push("a use through the portal never reached the line past it");
  return faults;
}

export function judgeAgainst(ours, theirs) {
  const compared = LANES.map((lane, i) => ({ lane, i })).filter(({ lane }) => !lane.oursOnly);
  if (compared.some(({ i }) => theirs.lanes[i].filter(Boolean).length !== TICS)) return ["UZDoom did not log every lane"];
  const shifts = [0, 1, -1].map((shift) => compared.map(({ lane, i }) => ({ lane, d: firstDifference(ours.lanes[i], theirs.lanes[i], shift) })).filter(({ d }) => d));
  const best = shifts.reduce((a, b) => (b.length < a.length ? b : a));
  const faults = best.map(({ lane, d }) => `${lane.name}: parts from UZDoom at tic ${d.tic}, ${d.text}`);
  if (!theirs.uses) faults.push("UZDoom's use never reached the line");
  return faults;
}

export function result(label, faults) {
  return { line: `${faults.length ? "FAIL" : "PASS"} ${label}: ${faults.join("; ") || `${LANES.length} lanes and a use through a portal went as they should`}`, failed: faults.length ? 1 : 0 };
}

export async function uzdoomRun(data, run = runUzdoomBeside) {
  const dir = tempDir("lineportalcross-uz-"), file = path.join(dir, "lineportalcross.wad");
  fs.writeFileSync(file, data);
  return readLog(await run({ pk3: file, map: "MAP01", chain: `wait ${START_DELAY + TICS + 20};+use;wait 5;-use;wait 10;quit`, dir: path.join(dir, "run"), backend: "gl" }));
}

export async function judgeLaunch(c, inst, label, files = {}, { theirs = () => uzdoomRun(buildCrossWad()), read = (f) => fs.readFileSync(f, "latin1"), waitTics = cap.waitTics, exec = cap.exec } = {}) {
  await waitTics(c, START_DELAY + TICS + 20);
  await exec(c, "+use");
  await waitTics(c, 5);
  await exec(c, "-use");
  await waitTics(c, 5);
  const ours = readLog(read(inst.log));
  return result(label, [...judgeOurs(ours), ...judgeAgainst(ours, await theirs())]);
}

runScenarioIfMain(import.meta.url, () => ({ name: "lineportalcross", wad: buildCrossWad(), maps: ["MAP01"], sides: [{ name: "vk", launchCvars: { sv_nomonsters: 0 } }], judgeLaunch }), compareEachLaunch);
