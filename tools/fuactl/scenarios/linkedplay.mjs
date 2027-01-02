// [Doruk-Aksoy] Linked portals played through, UZDoom against ours: exit 0 when things roll, fall, rise, fly and walk through linked lines and planes tic by tic as UZDoom's do, and sight, shots, blasts and a monster's look go on into the room past them; the links between rooms are as the map lays them, and a save loads them back.
//
// usage:  node scenarios/linkedplay.mjs [port]
import fs from "node:fs";
import path from "node:path";
import { UdmfMap, wad, mapLumps } from "../src/udmf.mjs";
import { AcsScript, ACSF, acsScripts, callFunc, callSpecial, PCD, SCRIPT } from "../src/acs.mjs";
import { compareLanes, emitLaneRows, FIX, logNumbers, readLanes, readRows } from "../src/lanelog.mjs";
import { THING, SPECIAL } from "../src/doomnums.mjs";
import { compareEachLaunch, runScenarioIfMain } from "../src/template.mjs";
import { runUzdoom } from "../src/uzdoom.mjs";
import { tempDir } from "../src/tempdir.mjs";
import * as cap from "../src/capture.mjs";

export const FAR_X = 4096, LANE_STEP = 1024, TICS = 60, START_DELAY = 5, GATE_X = 512, ROOM = 768, MIDDLE = 384, PLANE_Z = 256;
const AREA = { heightfloor: 0, heightceiling: PLANE_Z, texturefloor: "FLOOR4_8", textureceiling: "CEIL3_5", lightlevel: 192 };
const SIDE = { texturemiddle: "STARTAN2" };
const EDGE = { texturetop: "STARTAN2", texturebottom: "STARTAN2" };
const LINKED_LINE = 3, LINKED_PLANE = 6, FLOOR = 0, CEILING = 1;

const ROLLER = 20001, SHOT = 20002, WALKER = 20003, FAST = 20004, FALLER = 20005, PILLAR = 20006, DUMMY = 20007, SLEEPER = 20008, BALL = 20009, WIDE = 20010, GUN = 20020, PLAYER1 = 1;
const AIMFACING = 1 | 2 | 16, EXPLICIT = 4, LEVEL = AIMFACING | 8;
const bullet = (flags, pitch = 0) => `A_CustomBulletAttack(0, ${pitch}, 1, 40, "FuaPuff", 0, ${flags})`;

// [Doruk-Aksoy] Each lane is two rooms joined by a linked line in the near one's east wall, or the far one standing on the near one's linked ceiling; places are in the near room, or with `up` the far one.
export const LANES = [
  { name: "roll", join: "line", type: ROLLER, vel: [12, 0, 0], through: true },
  { name: "slant", join: "line", type: ROLLER, vel: [12, 3, 0], through: true },
  { name: "quick", join: "line", type: ROLLER, vel: [100, 6, 0], through: true },
  { name: "back", join: "line", type: ROLLER, vel: [-12, 1, 0], up: true, at: [200, MIDDLE], through: true },
  { name: "doorway", join: "line", type: ROLLER, vel: [0, 6, 0], at: [GATE_X - 8, 300], z: 40, through: false },
  { name: "lower", join: "line", type: FALLER, vel: [12, 0, 4], far: { heightfloor: -64 }, through: true },
  { name: "step", join: "line", type: FALLER, vel: [12, 0, 0], far: { heightfloor: 16 }, through: true },
  { name: "ledge", join: "line", type: FALLER, vel: [12, 0, 0], far: { heightfloor: 64 }, through: false },
  { name: "low", join: "line", type: ROLLER, vel: [12, 0, 0], far: { heightceiling: 60 }, through: false },
  // [Doruk-Aksoy] The pillar stands across the line, so its near half stops the roller on this side.
  { name: "halfway", join: "line", type: ROLLER, vel: [12, 0, 0], pillar: [8, MIDDLE, 0], through: false },
  // [Doruk-Aksoy] A wide body reaches so far out of the window that it stops what passes well away from it.
  { name: "reached", join: "line", type: ROLLER, vel: [0, 12, 0], at: [290, 60], pillar: [20, MIDDLE, 0], body: WIDE, through: false },
  { name: "missile", join: "line", type: SHOT, vel: [20, 3, 0], through: true },
  { name: "fast", join: "line", type: FAST, vel: [120, 0, 0], through: true },
  // [Doruk-Aksoy] Its turns are drawn by chance, so only ours is held to come out.
  { name: "walker", join: "line", type: WALKER, at: [440, MIDDLE], goal: true, through: true, oursOnly: true },
  // [Doruk-Aksoy] One that has never moved still has the floor it started over, in UZDoom too, so it rests on the seam.
  { name: "unmoved", join: "plane", type: FALLER, vel: [0, 0, 0], up: true, z: 120, through: false },
  { name: "fallslant", join: "plane", type: FALLER, vel: [6, 2, 0], up: true, z: 120, through: true },
  { name: "rise", join: "plane", type: ROLLER, vel: [1, 0, 8], through: true },
  { name: "riseslow", join: "plane", type: ROLLER, vel: [2, 1, 3.5], z: 120, through: true },
  // [Doruk-Aksoy] Compared until they land, where ours ends a flight on the spot it struck (features/plane-impact).
  { name: "shotup", join: "plane", type: SHOT, vel: [3, 0, 20], through: true, until: 23 },
  { name: "shotdown", join: "plane", type: SHOT, vel: [3, 0, -20], up: true, z: 120, through: true, until: 18 },
  { name: "bounce", join: "plane", type: BALL, vel: [3, 0, -12], up: true, z: 60, through: true },
  { name: "closed", join: "plane", type: FALLER, vel: [0, 0, 0], up: true, z: 120, far: { portal_floor_nopass: true }, through: false },
  { name: "perch", join: "plane", type: FALLER, vel: [1, 0, 0], up: true, z: 120, block: 240, through: true },
  { name: "onpillar", join: "plane", type: FALLER, vel: [0, 0, 0], up: true, z: 120, pillar: [MIDDLE, MIDDLE, 0], through: false },
  // [Doruk-Aksoy] Half out of its room, it meets a wall only the lower one has.
  { name: "across", join: "plane", type: ROLLER, vel: [12, 0, 0], z: 250, block: 255, at: [150, MIDDLE], through: false },
];
// [Doruk-Aksoy] From the south end of the map's range, which the lanes would pass if they began at 0.
export const laneY = (i) => i * LANE_STEP - 24 * 1024;
export const tidOf = (i) => 100 + i;
const GOAL_TID = 90;

// [Doruk-Aksoy] Rooms whose gun or blast at 10 tics is judged by the far dummy's health, or whose two ends look for each other.
export const POSTS = [
  { name: "shot", join: "line", fire: bullet(LEVEL), dummy: [160, 392, 0], hurt: 40, sees: 1 },
  { name: "aimed", join: "line", fire: bullet(AIMFACING), dummy: [200, MIDDLE, 120], hurt: 40, sees: 1 },
  { name: "slanted", join: "line", angle: 20, fire: bullet(LEVEL), dummy: [160, 535, 0], hurt: 40, sees: 1 },
  { name: "besidewindow", join: "line", fire: bullet(LEVEL), dummy: [60, 680, 0], hurt: 0, sees: 0 },
  { name: "shotup", join: "plane", fire: bullet(AIMFACING | EXPLICIT | 8, -60), dummy: [411, MIDDLE, 20], hurt: 40, sees: 1 },
  { name: "shotclosed", join: "plane", far: { portal_floor_nopass: true }, fire: bullet(AIMFACING | EXPLICIT | 8, -60), dummy: [411, MIDDLE, 20], hurt: null, sees: null },
  { name: "blast", join: "line", at: [480, MIDDLE], fire: "A_Explode(100, 128, 0)", dummy: [60, MIDDLE, 0], hurt: null, sees: 1 },
  { name: "blastup", join: "plane", z: 190, fire: "A_Explode(100, 128, 0)", dummy: [MIDDLE, MIDDLE, 30], hurt: null, sees: 1 },
];
const postY = (i) => laneY(LANES.length + i);
const gunTid = (i) => 200 + i, dummyTid = (i) => 300 + i;
export const LOOK_ROOM = LANES.length + POSTS.length;

const actor = (name, number, body, states) => `actor ${name} ${number ?? ""}\n{\n${body}\tStates\n\t{\n${states}\t}\n}\n`;
const still = (frame, death) => `\tSpawn:\n\t\t${frame} -1\n\t\tStop\n${death ? `\tDeath:\n\t\t${death} -1\n\t\tStop\n` : ""}`;
const SIZE = (radius, height) => `\tRadius ${radius}\n\tHeight ${height}\n`;
export function buildDecorate() {
  return [
    actor("FuaRoller", ROLLER, `${SIZE(16, 32)}\t+SOLID\n\t+NOGRAVITY\n\t+NOFRICTION\n\t+DROPOFF\n`, still("PLAY A")),
    `actor FuaFaller : FuaRoller ${FALLER}\n{\n\t-NOGRAVITY\n}\n`,
    actor("FuaShot", SHOT, `${SIZE(6, 8)}\tProjectile\n`, still("BAL1 A", "BAL1 C")),
    actor("FuaFast : FastProjectile", FAST, `${SIZE(6, 8)}\tProjectile\n`, still("BAL1 A", "BAL1 C")),
    actor("FuaBall", BALL, `${SIZE(6, 8)}\t+NOGRAVITY\n\tBounceType Hexen\n\tBounceFactor 1.0\n\tProjectile\n`, still("BAL1 A", "BAL1 C")),
    actor("FuaPillar", PILLAR, `${SIZE(20, 290)}\t+SOLID\n\t+NOGRAVITY\n`, still("PLAY A")),
    actor("FuaWide", WIDE, `${SIZE(250, 200)}\t+SOLID\n\t+NOGRAVITY\n`, still("PLAY A")),
    actor("FuaWalker", WALKER, `\tMonster\n${SIZE(20, 56)}\tSpeed 8\n`, `\tSpawn:\n\t\tPOSS A 4 A_Look\n\t\tLoop\n\tSee:\n\t\tPOSS A 4 A_Chase("", "")\n\t\tLoop\n`),
    actor("FuaDummy", DUMMY, `\tHealth 1000\n\tMass 100\n${SIZE(20, 56)}\t+SOLID\n\t+SHOOTABLE\n\t+NOBLOOD\n\t+NOGRAVITY\n\t+DONTTHRUST\n`, still("PLAY A")),
    actor("FuaSleeper", SLEEPER, `\tHealth 1000\n${SIZE(20, 56)}\t+SOLID\n\t+SHOOTABLE\n`, `\tSpawn:\n\t\tPOSS A 4 A_Look\n\t\tLoop\n\tSee:\n\t\tPOSS A 1 ACS_ExecuteAlways(2, 0, ${LOOK_ROOM})\n\t\tPOSS A -1\n\t\tStop\n`),
    actor("FuaPuff", null, "\t+NOBLOCKMAP\n\t+NOGRAVITY\n\t+ALWAYSPUFF\n\t+PUFFONACTORS\n", `\tSpawn:\n\t\tPUFF A 1\n\t\tStop\n`),
    // [Doruk-Aksoy] One tic first, since a map draws how long its things' first states last.
    ...POSTS.map((post, i) => actor(`FuaGun${i}`, GUN + i, `${SIZE(16, 56)}\t+NOGRAVITY\n`, `\tSpawn:\n\t\tPOSS A 1\n\t\tPOSS A 10\n\t\tPOSS A 1 ${post.fire}\n\t\tPOSS A -1\n\t\tStop\n`)),
  ].join("");
}

// [Doruk-Aksoy] A linked line that leads to another.
export const linkLine = (own, other) => ({ special: SPECIAL.Line_SetPortal, id: own, arg0: other, arg1: own, arg2: LINKED_LINE });
// [Doruk-Aksoy] A linked line from (x, y1) to (x, y2) with a closet 64 deep behind it, since UZDoom lets nothing through a one-sided one.
export function linkedGate(m, x, y1, y2, sector, side, line, closet) {
  const behind = m.sector(closet), out = y1 > y2 ? 64 : -64, edge = { texturetop: side.texturemiddle, texturebottom: side.texturemiddle };
  m.opening(x, y1, x, y2, sector, behind, edge, edge, line);
  for (const e of [[x, y1, x + out, y1], [x + out, y1, x + out, y2], [x + out, y2, x, y2]]) m.wall(...e, behind, side);
}

// [Doruk-Aksoy] The west and south lines of a room tagged `lower` and of the one tagged `upper` that stands on its linked ceiling: the west ones link the ceiling and the south ones the floor, each from its own room's to the same wall of the other.
export function linkPlanes(lower, upper) {
  const plane = (own, which, ref) => ({ special: SPECIAL.Sector_SetPortal, arg0: own, arg1: LINKED_PLANE, arg2: which, arg3: ref });
  return { lower: { west: plane(lower, CEILING, 0), south: plane(upper, FLOOR, 1) }, upper: { west: plane(lower, CEILING, 1), south: plane(upper, FLOOR, 0) } };
}

// [Doruk-Aksoy] One lane's near and far rooms and the link between them, its line ids and sector tags its own.
export function addRooms(m, i, { join, far = {}, block }) {
  const y = laneY(i), id = 1000 + 2 * i, top = y + ROOM;
  if (join === "line") {
    const near = m.sector(AREA), away = m.sector({ ...AREA, ...far });
    for (const e of [[GATE_X, y, 0, y], [0, y, 0, top], [0, top, GATE_X, top], [GATE_X, top, GATE_X, y + 512], [GATE_X, y + 256, GATE_X, y]]) m.wall(...e, near, SIDE);
    linkedGate(m, GATE_X, y + 512, y + 256, near, SIDE, linkLine(id, id + 1), AREA);
    for (const e of [[FAR_X + ROOM, y, FAR_X, y], [FAR_X, y, FAR_X, y + 256], [FAR_X, y + 512, FAR_X, top], [FAR_X, top, FAR_X + ROOM, top], [FAR_X + ROOM, top, FAR_X + ROOM, y]]) m.wall(...e, away, SIDE);
    linkedGate(m, FAR_X, y + 256, y + 512, away, SIDE, linkLine(id + 1, id), AREA);
    return { near, away };
  }
  const links = linkPlanes(id, id + 1), walls = (of) => (edge) => ({ side: SIDE, line: of[edge] ?? {} });
  const near = m.room(0, y, ROOM, top, { ...AREA, id }, walls(links.lower));
  const away = m.room(FAR_X, y, FAR_X + ROOM, top, { ...AREA, heightfloor: PLANE_Z, heightceiling: 2 * PLANE_Z, id: id + 1, ...far }, walls(links.upper));
  if (block !== undefined) m.block(320, y + 320, 448, y + 448, { ...AREA, heightfloor: block, id }, near, () => EDGE, () => EDGE);
  return { near, away };
}

export const STRINGS = ["linkedlane ", " ", "linkedpost ", "linkedlook "];
export function buildScript() {
  const s = new AcsScript();
  s.emit(PCD.DELAYDIRECT, START_DELAY);
  LANES.forEach((lane, i) => {
    if (lane.goal) s.emit(...callSpecial(SPECIAL.Thing_SetGoal, [tidOf(i), GOAL_TID, 0, 1]));
    else s.emit(...callFunc(ACSF.SetActorVelocity, [tidOf(i), ...lane.vel.map((v) => v * FIX), 0, 0]), PCD.DROP);
  });
  emitLaneRows(s, { tids: LANES.map((_, i) => tidOf(i)), tics: TICS });
  POSTS.forEach((_, i) => s.emit(...logNumbers(2, 1, [[PCD.PUSHNUMBER, i], [PCD.PUSHNUMBER, dummyTid(i), PCD.PUSHNUMBER, 0, PCD.GETACTORPROPERTY], callFunc(ACSF.CheckSight, [gunTid(i), dummyTid(i), 0])])));
  s.emit(PCD.TERMINATE);
  return s.words();
}

export function buildLinkedWad() {
  const m = new UdmfMap();
  LANES.forEach((lane, i) => {
    addRooms(m, i, lane);
    const y = laneY(i), [x, along] = lane.at ?? [lane.join === "line" ? 256 : MIDDLE, MIDDLE];
    const height = lane.z ?? (lane.type === FALLER || lane.goal ? 0 : 40);
    m.thing({ x: x + (lane.up ? FAR_X : 0), y: y + along, height, angle: lane.goal ? 0 : 30, type: lane.type, id: tidOf(i) });
    if (lane.pillar) m.thing({ x: (lane.join === "line" ? FAR_X : 0) + lane.pillar[0], y: y + lane.pillar[1], height: lane.pillar[2], angle: 0, type: lane.body ?? PILLAR });
    if (lane.goal) m.thing({ x: FAR_X + 600, y: y + MIDDLE, angle: 0, type: THING.PatrolPoint, id: GOAL_TID });
  });
  POSTS.forEach((post, i) => {
    addRooms(m, LANES.length + i, post);
    const y = postY(i), [x, along] = post.at ?? [256, MIDDLE], [dx, dy, height] = post.dummy;
    m.thing({ x, y: y + along, height: post.z ?? 0, angle: post.angle ?? 0, type: GUN + i, id: gunTid(i) });
    m.thing({ x: FAR_X + dx, y: y + dy, height, angle: 0, type: DUMMY, id: dummyTid(i) });
  });
  // [Doruk-Aksoy] The player in front of a linked line, a sleeper facing them past it and one facing away.
  const y = laneY(LOOK_ROOM);
  addRooms(m, LOOK_ROOM, { join: "line" });
  m.thing({ x: 256, y: y + MIDDLE, angle: 0, type: PLAYER1 });
  m.thing({ x: FAR_X + 300, y: y + 400, angle: 180, type: SLEEPER });
  m.thing({ x: FAR_X + 300, y: y + 330, angle: 0, type: SLEEPER });
  const behavior = acsScripts([
    { code: buildScript(), type: SCRIPT.OPEN, number: 1 },
    { code: [...logNumbers(3, 1, [[PCD.PUSHNUMBER, 0, PCD.GETACTORX], [PCD.PUSHNUMBER, 0, PCD.GETACTORY]]), PCD.TERMINATE], type: SCRIPT.CLOSED, number: 2, args: 1 },
  ], STRINGS);
  return wad([{ name: "DECORATE", data: buildDecorate() }, ...mapLumps("MAP01", m, { behavior })]);
}

export function readLog(log) {
  const posts = [];
  for (const [i, health, sees] of readRows(log, "linkedpost")) posts[i] = { hurt: 1000 - health, sees };
  return { lanes: readLanes(log, "linkedlane", LANES.length), posts, woken: readRows(log, "linkedlook").map(([x, y]) => [x / FIX, y / FIX - laneY(LOOK_ROOM)]) };
}

const isFar = (row) => row.x >= FAR_X / 2;
export function judgeOurs(run) {
  const faults = [];
  LANES.forEach((lane, i) => {
    const rows = run.lanes[i].filter(Boolean);
    if (rows.length !== TICS) return faults.push(`${lane.name}: ${rows.length} of ${TICS} tics logged`);
    const got = rows.some((r) => isFar(r) !== Boolean(lane.up)), last = rows.at(-1);
    if (got !== lane.through) faults.push(`${lane.name}: ${got ? "went through" : "never came out"}, at (${last.x.toFixed(1)}, ${(last.y - laneY(i)).toFixed(1)}, ${last.z.toFixed(1)})`);
  });
  POSTS.forEach((post, i) => {
    const got = run.posts[i];
    if (!got) return faults.push(`${post.name}: nothing logged`);
    for (const k of ["hurt", "sees"]) if (post[k] !== null && got[k] !== post[k]) faults.push(`${post.name}: ${k} ${got[k]}, not ${post[k]}`);
  });
  if (run.woken.length !== 1) faults.push(`${run.woken.length} sleepers woke, not the one facing the player`);
  return faults;
}

export function judgeAgainst(ours, theirs) {
  const faults = compareLanes(LANES, ours.lanes, theirs.lanes, TICS);
  POSTS.forEach((post, i) => {
    const a = ours.posts[i], b = theirs.posts[i];
    if (!b) return faults.push(`${post.name}: UZDoom logged nothing`);
    for (const k of ["hurt", "sees"]) if (a?.[k] !== b[k]) faults.push(`${post.name}: ${k} ${a?.[k]} where UZDoom has ${b[k]}`);
  });
  if (ours.woken.length !== theirs.woken.length) faults.push(`${ours.woken.length} sleepers woke, where UZDoom wakes ${theirs.woken.length}`);
  return faults;
}

// [Doruk-Aksoy] Every lane's two rooms are linked both ways by the same step back and forth.
export function judgeLinks(links) {
  const rooms = LANES.length + POSTS.length + 1, faults = [];
  if (links.length !== 2 * rooms) faults.push(`${links.length} links between groups, not ${2 * rooms}`);
  for (const l of links) {
    const back = links.find((o) => o.from === l.to && o.to === l.from);
    if (!back || back.dx !== -l.dx || back.dy !== -l.dy) faults.push(`group ${l.from}'s link to ${l.to} doesn't come back`);
    else if (![FAR_X, FAR_X - GATE_X].includes(Math.abs(l.dx)) || l.dy !== 0) faults.push(`group ${l.from}'s link to ${l.to} goes (${l.dx}, ${l.dy})`);
  }
  return faults;
}

// [Doruk-Aksoy] How far each linked plane's reference line stands from its anchor.
export function planeSteps({ linedef, vertex }) {
  const planes = linedef.filter((l) => l.special === SPECIAL.Sector_SetPortal), middle = (l, k) => (vertex[l.v1][k] + vertex[l.v2][k]) / 2;
  return planes.filter((l) => l.arg3 === 0).map((l) => {
    const refs = planes.filter((o) => o.arg0 === l.arg0 && o.arg2 === l.arg2 && o.arg3 === 1);
    return refs.length === 1 ? [middle(refs[0], "x") - middle(l, "x"), middle(refs[0], "y") - middle(l, "y")] : null;
  });
}

export function result(label, faults) {
  return { line: `${faults.length ? "FAIL" : "PASS"} ${label}: ${faults.join("; ") || `${LANES.length} lanes, ${POSTS.length} posts and a look went through linked portals as UZDoom's do`}`, failed: faults.length ? 1 : 0 };
}

// [Doruk-Aksoy] What UZDoom logs in so many tics of a wad's MAP01.
export function uzdoomLog(name, data, tics, run = runUzdoom) {
  const dir = tempDir(`${name}-uz-`), file = path.join(dir, `${name}.wad`);
  fs.writeFileSync(file, data);
  return run({ pk3: file, map: "MAP01", chain: `wait ${tics};quit`, dir: path.join(dir, "run"), backend: "gl" });
}
export const uzdoomRun = (data, run) => readLog(uzdoomLog("linkedplay", data, START_DELAY + TICS + 20, run));

const SAVE = "fuactl_linkedplay.zds";
export const readLinks = async (c) => (await c.rpc("world.portals", {})).links ?? [];
// [Doruk-Aksoy] What a save and its load change of the links between groups.
export async function judgeReload(c, before, { waitTics = cap.waitTics, exec = cap.exec, waitInLevel = cap.waitInLevel } = {}) {
  await exec(c, `save ${SAVE}`, { quietMs: 300 });
  await exec(c, `load ${SAVE}`, { quietMs: 400 });
  await waitInLevel(c, undefined, { pressThrough: true });
  await waitTics(c, 5);
  return JSON.stringify(await readLinks(c)) !== JSON.stringify(before) ? ["the loaded save links other groups"] : [];
}
export async function judgeLaunch(c, inst, label, files = {}, { theirs = () => uzdoomRun(buildLinkedWad()), read = (f) => fs.readFileSync(f, "latin1"), waitTics = cap.waitTics, ...deps } = {}) {
  await waitTics(c, START_DELAY + TICS + 20);
  const ours = readLog(read(inst.log)), before = await readLinks(c);
  return result(label, [...judgeOurs(ours), ...judgeAgainst(ours, theirs()), ...judgeLinks(before), ...await judgeReload(c, before, { waitTics, ...deps })]);
}

// [Doruk-Aksoy] Notarget toggled back off (the launch turns it on), since no sleeper sees such a player.
runScenarioIfMain(import.meta.url, () => ({ name: "linkedplay", wad: buildLinkedWad(), maps: ["MAP01"], sides: [{ name: "vk", launchCvars: { sv_nomonsters: 0 }, commands: ["notarget"] }], judgeLaunch }), compareEachLaunch);
