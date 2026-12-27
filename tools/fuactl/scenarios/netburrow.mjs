// [MGOOOOOO] A server's burrowing missiles (features/burrow) through a wall, into a monster at the far face, still inside the wall when a client joins, a bouncer whose BurrowDistance ACS cuts short, one dead and buried under the floor, and a +BOUNCEBEFOREBURROW bouncer, hosted with a player and an observer on the snapshot netcode: exit 0 when every client's copy is where the server's is (the joined drill read as it flies out, the bouncers as they fly back, the buried one in its frame too) and the struck monster's health agrees.
//
// usage:  node scenarios/netburrow.mjs
import fs from "node:fs";
import os from "node:os";
import path from "node:path";
import { UdmfMap, wad, mapLumps, pk3 } from "../src/udmf.mjs";
import { acsScripts, callFunc, ACSF, PCD } from "../src/acs.mjs";
import { THING } from "../src/doomnums.mjs";
import { runScenarioIfMain, compareNetplay } from "../src/template.mjs";
import { addClient, SNAP_SERVER_CVARS } from "../src/netplay.mjs";
import * as cap from "../src/capture.mjs";
import { parseCapture, commandNames, countByName, ENUMS } from "../src/netcap.mjs";

const ROOM = { heightfloor: 0, heightceiling: 256, texturefloor: "FLOOR4_8", textureceiling: "CEIL3_5", lightlevel: 192 };
const WALL = { texturemiddle: "STARTAN2" };
const SPOT_TID = 10;
const ACTOR_TID = 100;
const isDrill = (a) => /^ZXNet(Drill|Bouncer)/.test(a.c);

// [MGOOOOOO] Each map: the actors puke 1 spawns at spots SPOT_TID.. with tids from ACTOR_TID (class, x, y, z), ACS run after them, and whether a client joins while the drill is inside the wall (read as it flies out) or the drill is read flying back.
export const MAPS = {
  MAP01: { title: "Through a wall", spawn: [["ZXNetDrill", 496, 128, 64]] },
  MAP02: { title: "Strikes coming out", spawn: [["ZXNetDummy", 600, 128, 0], ["ZXNetDrillStrike", 496, 128, 32]] },
  // [MGOOOOOO] A joiner's copy arrives inside the wall and could not plan the rest itself; without the server's run it is still in the wall when the server's flies out.
  MAP03: { title: "Joined mid-burrow", spawn: [["ZXNetDrillSlow", 496, 128, 64]], lateJoin: true },
  // [MGOOOOOO] The server's script cuts the bouncer's BurrowDistance to 16, so it bounces off the 64 wall: a client's copy held at the face, or burrowing on the class's 128, is far from it.
  MAP04: { title: "A bouncer cut short by ACS", spawn: [["ZXNetBouncer", 496, 128, 64]], flyingBack: true,
    after: [PCD.PUSHNUMBER, ACTOR_TID, PCD.PUSHNUMBER, 57, PCD.PUSHNUMBER, 16 * 65536, PCD.SETACTORPROPERTY] },
  // [MGOOOOOO] A dead end 32 under the floor: a copy the floor lifted after the explosion, or one shown its Death state, is not where the server's is.
  MAP05: { title: "Buried in the floor", spawn: [["ZXNetDrillBuried", 256, 128, 64]], buried: true },
  // [MGOOOOOO] +BOUNCEBEFOREBURROW bounces it off the 64 wall it could burrow: a client's copy that burrowed first is in the east room.
  MAP06: { title: "Bounces before it burrows", spawn: [["ZXNetBouncerFirst", 496, 128, 64]], flyingBack: true },
  // [Kaori-Chani] Read every tic as it flies out: a mirror whose last record left it inside the wall must not wait there for the server's next position.
  MAP07: { title: "Read as it flies out", spawn: [["ZXNetDrill", 496, 128, 64]], flyingOut: true },
  // [MGOOOOOO] Traced maps are read every tic, each client's drill on the path the server's took and never past a face its bound names.
  // [MGOOOOOO] Straight down (8 along, 4 down a tic) into a block's top at x 444 and out its east side at z 90, then spent on the room's floor: a mirror held to the block's top leaves the server's path.
  MAP08: { title: "Down through a floor", build: blockRoom, spawn: [["ZXNetDrillDown", 300, 128, 200]], traced: true,
    ends: [(d) => Math.abs(d.x - 700) < 1 && Math.abs(d.z) < 1, "on the room's floor at x 700, where its flight line meets it"] },
  // [MGOOOOOO] Straight up (8 along, 4 up a tic) into a low ceiling at x 428, where its top first touches it, out its east side, then spent on the room's ceiling where its flight line meets it.
  MAP09: { title: "Up through a ceiling", build: lowCeilingRoom, spawn: [["ZXNetDrillUp", 300, 128, 56]], traced: true,
    ends: [(d) => Math.abs(d.x - 684) < 1 && Math.abs(d.z - 248) < 1, "on the room's ceiling at x 684, where its flight line meets it"] },
  // [MGOOOOOO] A walls-only drill on the same path is refused by the block's top, and no copy goes under it.
  MAP10: { title: "Walls-only on a floor", build: blockRoom, spawn: [["ZXNetDrillWallsDown", 300, 128, 200]], traced: true,
    bound: (d) => 127 - d.z, ends: [(d) => d.x > 430 && d.x < 450 && Math.abs(d.z - 128) < 1, "on the block's top at x 444"] },
  // [MGOOOOOO] A floors-only drill is refused there too, as it cannot leave by the block's side, and no copy goes under the top though its class burrows floors.
  MAP11: { title: "Floors-only, no way out", build: blockRoom, spawn: [["ZXNetDrillFloorsDown", 300, 128, 200]], traced: true,
    bound: (d) => 127 - d.z, ends: [(d) => d.x > 430 && d.x < 450 && Math.abs(d.z - 128) < 1, "on the block's top at x 444"] },
  // [MGOOOOOO] A drill that may burrow only 32 is refused by the 64 wall, and no copy goes into it though its class burrows walls.
  MAP12: { title: "Too thick a wall", spawn: [["ZXNetDrillShort", 300, 128, 64]], traced: true,
    bound: (d) => d.x - 505, ends: [(d) => d.x > 490 && d.x < 505, "at the wall's face"] },
  // [Kaori-Chani] MAP07 with an outer wall the drill can't burrow 280 past the way out: a mirror
  // whose last record left it inside the first wall must not stop there for the second.
  MAP13: { title: "Flies out at a near wall", build: narrowEast,
    spawn: [["ZXNetDrill", 496, 128, 64]], flyingOut: true,
    ends: [(d) => d.x > 840 && d.x < 864, "at the narrow east room's far wall"] },
};

// [MGOOOOOO] The maps read every tic.
export const TRACED = Object.keys(MAPS).filter((map) => MAPS[map].traced);

// [Kaori-Chani] The usual two rooms, the east one only to x 864.
function narrowEast(m) {
  m.room(0, 0, 512, 256, ROOM, () => ({ side: WALL }));
  m.room(576, 0, 864, 256, ROOM, () => ({ side: WALL }));
}

// [MGOOOOOO] One room to x 1024 with a block 128 high from x 384 to 512.
function blockRoom(m) {
  const r = m.room(0, 0, 1024, 256, ROOM, () => ({ side: WALL }));
  m.block(384, 32, 512, 224, { ...ROOM, heightfloor: 128 }, r, () => ({ texturebottom: "STEP1" }));
}

// [MGOOOOOO] One room to x 1024 with its ceiling down at 128 from x 384 to 512.
function lowCeilingRoom(m) {
  const r = m.room(0, 0, 1024, 256, ROOM, () => ({ side: WALL }));
  m.block(384, 32, 512, 224, { ...ROOM, heightceiling: 128 }, r, () => ({ texturetop: "STEP1" }));
}

// [MGOOOOOO] A west room to x 512, 64 of solid wall, and an east room to 1024, or the map's own build, with player starts in the west.
export function buildMap(map) {
  const m = new UdmfMap();
  if (MAPS[map].build) MAPS[map].build(m);
  else {
    m.room(0, 0, 512, 256, ROOM, () => ({ side: WALL }));
    m.room(576, 0, 1024, 256, ROOM, () => ({ side: WALL }));
  }
  MAPS[map].spawn.forEach(([, x, y, height], i) => m.thing({ x, y, height, angle: 0, type: THING.MapSpot, id: SPOT_TID + i }));
  for (const [type, y] of [[1, 32], [2, 224], [3, 192]]) m.thing({ x: 64, y, angle: 0, type });
  return m;
}

export const DECORATE = `
Actor ZXNetDrill
{
  Projectile
  Radius 8
  Height 8
  Damage 0
  +CANBURROW
  BurrowCount 1
  States
  {
  Spawn:
    BAL1 A -1 NoDelay A_ChangeVelocity(10, 0, 0, CVF_REPLACE)
    Stop
  Death:
    BAL1 A -1
    Stop
  }
}

Actor ZXNetDrillSlow : ZXNetDrill
{
  BurrowEnterTime 1050
}

Actor ZXNetDrillStrike : ZXNetDrill
{
  Damage 5
}

Actor ZXNetBouncer : ZXNetDrill
{
  +BOUNCEONWALLS
  BounceFactor 1.0
  WallBounceFactor 1.0
  BounceCount 2
}

Actor ZXNetBouncerFirst : ZXNetBouncer
{
  +BOUNCEBEFOREBURROW
}

Actor ZXNetDrillBuried : ZXNetDrill
{
  +BURROWDEADENDS
  BurrowDistance 32
  States
  {
  Spawn:
    BAL1 A -1 NoDelay A_ChangeVelocity(0, 0, -8, CVF_REPLACE)
    Stop
  Burrow.DeadEnd:
    BAL2 A -1
    Stop
  }
}

Actor ZXNetDrillDown : ZXNetDrill
{
  States
  {
  Spawn:
    BAL1 A -1 NoDelay A_ChangeVelocity(8, 0, -4, CVF_REPLACE)
    Stop
  }
}

Actor ZXNetDrillUp : ZXNetDrill
{
  States
  {
  Spawn:
    BAL1 A -1 NoDelay A_ChangeVelocity(8, 0, 4, CVF_REPLACE)
    Stop
  }
}

Actor ZXNetDrillWallsDown : ZXNetDrillDown
{
  -CANBURROW
  +CANBURROWWALLS
}

Actor ZXNetDrillFloorsDown : ZXNetDrillDown
{
  -CANBURROW
  +CANBURROWFLOORS
}

Actor ZXNetDrillShort : ZXNetDrill
{
  BurrowDistance 32
}

Actor ZXNetDummy
{
  Monster
  Radius 16
  Height 56
  Health 1000
  PainChance 0
  States
  {
  Spawn:
    TROO A -1
    Stop
  }
}
`;

// [MGOOOOOO] Script 1, puked on the server, spawns the map's actors facing east, then runs its after code.
export function behavior(map) {
  const { spawn, after = [] } = MAPS[map];
  const code = spawn.flatMap((_, i) => [...callFunc(ACSF.SpawnSpotForced, [i, SPOT_TID + i, ACTOR_TID + i, 0]), PCD.DROP]);
  return acsScripts([{ code: [...code, ...after, PCD.TERMINATE], open: false, number: 1 }], spawn.map(([cls]) => cls), { enhanced: true });
}

export function buildNetBurrowPk3() {
  const maps = Object.keys(MAPS);
  return pk3([
    ...maps.map((map) => ({ name: `maps/${map}.wad`, data: wad(mapLumps(map, buildMap(map), { behavior: behavior(map) })) })),
    { name: "decorate.txt", data: DECORATE },
    { name: "mapinfo.txt", data: maps.map((map) => `map ${map} "${MAPS[map].title}"\n{\n}\n`).join("") },
  ]);
}

// [MGOOOOOO] How far a client's copy may rest from the server's; each drill ends in an explosion, whose command carries the server's place.
export const REST_UNITS = 2;
// [MGOOOOOO] How far a copy read mid-flight may trail the server's: 10 a tic over a 100 ms ping's few tics and the reads' spread; one left in the wall trails by over a hundred.
export const FLIGHT_UNITS = 80;
// [MGOOOOOO] How far a copy read while the drill sinks in (24 units over 30 seconds) may sit from the server's; one that never had the server's run flew on at 10 a tic.
export const DIG_UNITS = 8;

// [MGOOOOOO] What is wrong with one machine's actors of these classes against the server's: missing, more than `units` elsewhere, in another frame when `frames` asks, or (for a monster) a different health.
export function judgeCopies(server, client, classes, units = REST_UNITS, { frames = false } = {}) {
  const faults = [];
  for (const cls of classes) {
    const s = server.find((a) => a.c === cls), c = client.find((a) => a.c === cls);
    if (!s) { faults.push(`the server holds no ${cls}`); continue; }
    if (!c) { faults.push(`holds no ${cls}`); continue; }
    const apart = Math.hypot(s.x - c.x, s.y - c.y, s.z - c.z);
    if (apart > units) faults.push(`its ${cls} rests at (${c.x.toFixed(1)}, ${c.y.toFixed(1)}, ${c.z.toFixed(1)}), ${apart.toFixed(1)} from the server's`);
    if (frames && s.sprite !== c.sprite) faults.push(`its ${cls} shows ${c.sprite} where the server's shows ${s.sprite}`);
    if (s.health !== undefined && s.player === -1 && cls === "ZXNetDummy" && s.health !== c.health) faults.push(`its ${cls} has ${c.health} health where the server's has ${s.health}`);
  }
  return faults;
}

// [MGOOOOOO] The server's own outcome: a drill through the wall, its one burrow spent, explodes on the east room's far wall, and the struck monster lost health.
export function judgeServer(map, actors) {
  const drill = actors.find(isDrill);
  if (!drill) return ["the server holds no drill"];
  if (MAPS[map].ends) {
    const [ok, what] = MAPS[map].ends;
    return ok(drill) && drill.vx === 0 && drill.vz === 0 ? [] : [`the server's drill was at (${drill.x.toFixed(1)}, ${drill.z.toFixed(1)}) moving ${drill.vx.toFixed(1)}, ${drill.vz.toFixed(1)} when read, not at rest ${what}`];
  }
  if (MAPS[map].flyingBack)
    return drill.x > 100 && drill.x < 480 && drill.vx < 0 ? [] : [`the server's bouncer was at x ${drill.x.toFixed(1)} moving ${drill.vx.toFixed(1)} a tic when read, not bounced back off the wall`];
  if (MAPS[map].lateJoin)
    return drill.x > 640 && drill.x < 1000 ? [] : [`the server's drill was at x ${drill.x.toFixed(1)} when read, not flying out of the wall`];
  if (MAPS[map].buried)
    return drill.z < -16 && drill.sprite === "BAL2A" ? [] : [`the server's drill rests at z ${drill.z.toFixed(1)} in ${drill.sprite}, not buried in its Burrow.DeadEnd state`];
  if (map === "MAP02") {
    const dummy = actors.find((a) => a.c === "ZXNetDummy");
    if (!dummy || dummy.health >= 1000) return ["the server's monster was never struck"];
    return drill.x > 576 && drill.x < 600 ? [] : [`the server's drill exploded at x ${drill.x.toFixed(1)}, not at the far face`];
  }
  return drill.x > 1000 ? [] : [`the server's drill ended at x ${drill.x.toFixed(1)}, short of the east room's far wall`];
}

const actorsOf = async (c, extra = {}) => (await c.rpc("world.actors", { limit: 100000, ...extra }))?.actors || [];
// [MGOOOOOO] A machine's game tic, so a failure can say whether a client simply ran slow.
const ticOf = async (c) => (await c.rpc("world.actors", { limit: 1 }))?.tic ?? null;

// [Kaori-Chani] Each client's worst lag behind the server's drill, read every tic from the server's past x `from` until it is past `until`.
async function worstLags(sc, clients, drawnOf, from, until) {
  await waitServerDrillPast(sc, from);
  const worst = clients.map(() => 0);
  for (let i = 0; i < 200; i++) {
    const [server, ...reads] = await Promise.all([actorsOf(sc), ...clients.map((c) => drawnOf(c))]);
    const drill = server.find(isDrill);
    if (!drill || drill.x > until) break;
    reads.forEach((rows, k) => { worst[k] = Math.max(worst[k], drillLag(server, rows)); });
    await cap.waitTics(sc, 1);
  }
  return worst;
}

// [MGOOOOOO] How far a drill sits from the path the server's took, the line through each two places it was read at in turn.
export function offPath(path, d) {
  if (!path.length) return 0;
  let best = Math.hypot(d.x - path[0].x, d.y - path[0].y, d.z - path[0].z);
  for (let k = 1; k < path.length; k++) {
    const a = path[k - 1], b = path[k];
    const ux = b.x - a.x, uy = b.y - a.y, uz = b.z - a.z, len2 = ux * ux + uy * uy + uz * uz;
    const t = len2 ? Math.max(0, Math.min(1, ((d.x - a.x) * ux + (d.y - a.y) * uy + (d.z - a.z) * uz) / len2)) : 0;
    best = Math.min(best, Math.hypot(d.x - a.x - t * ux, d.y - a.y - t * uy, d.z - a.z - t * uz));
  }
  return best;
}

// [MGOOOOOO] How far a copy may stray off the server's path, a tic's climb a mirror extrapolating past where a plane stopped the server's may carry until its next record, and past a face its drill was refused at.
export const LINE_UNITS = 6;
export const FACE_UNITS = 1;
// [MGOOOOOO] Reads this near where the server's drill rests are left out of the path's measure, as a mirror may run on a tic past a plane's impact before the explosion's record.
export const REST_SPAN = 16;

// [MGOOOOOO] One client's worst stray off the server's path, away from where the server's drill rests, and past the bound, with where its drill was then.
export function worstOf(drills, { bound }, path) {
  const rest = path[path.length - 1];
  const w = { line: 0, lineAt: null, face: 0, faceAt: null };
  for (const d of drills) {
    const line = rest && Math.hypot(d.x - rest.x, d.y - rest.y, d.z - rest.z) < REST_SPAN ? 0 : offPath(path, d), face = bound ? bound(d) : 0;
    if (line > w.line) Object.assign(w, { line, lineAt: d });
    if (face > w.face) Object.assign(w, { face, faceAt: d });
  }
  return w;
}

// [MGOOOOOO] The server's drill and each client's read every tic from the puke until the server's has rested 10 tics, each client's judged by worstOf against the server's path, which starts at the drill's spot, as the first read may come a few tics after its spawn.
async function traceCopies(sc, clients, drawnOf, map) {
  const [, x, y, z] = map.spawn[0];
  const drills = clients.map(() => []), path = [{ x, y, z }];
  let still = 0;
  for (let i = 0; i < 400 && still < 10; i++) {
    const [server, ...reads] = await Promise.all([actorsOf(sc), ...clients.map((c) => drawnOf(c))]);
    const s = server.find(isDrill);
    if (s) path.push(s);
    still = s && s.vx === 0 && s.vy === 0 && s.vz === 0 ? still + 1 : 0;
    reads.forEach((rows, k) => { const d = rows.find(isDrill); if (d) drills[k].push(d); });
    await cap.waitTics(sc, 1);
  }
  return drills.map((ds) => worstOf(ds, map, path));
}

// [MGOOOOOO] What a client's worst reads say of it: off the server's path by more than LINE_UNITS, or past the face by more than FACE_UNITS.
export function judgeTrace(w) {
  const at = (d) => `(${d.x.toFixed(1)}, ${d.y.toFixed(1)}, ${d.z.toFixed(1)})`;
  return [...(w.line > LINE_UNITS ? [`its drill strayed ${w.line.toFixed(1)} off the server's path, at ${at(w.lineAt)}`] : []),
    ...(w.face > FACE_UNITS ? [`its drill went ${w.face.toFixed(1)} past the face the server's was refused at, at ${at(w.faceAt)}`] : [])];
}

// [MGOOOOOO] Polls the server until its drill is past x, or two minutes of play have gone by.
async function waitServerDrillPast(sc, x) {
  for (let i = 0; i < 1400; i++) {
    const drill = (await actorsOf(sc)).find(isDrill);
    if (drill && drill.x > x) return;
    await cap.waitTics(sc, 3);
  }
}

// [Kaori-Chani] A config's snapshot level, the engine's default of 2 when it sets none.
export function snapLevel(config) {
  return config.serverCvars?.fua_snap_nolegacy ?? 2;
}

// [Kaori-Chani] A client's actors as it draws them: under the snapshot a mirror in place of the hidden legacy copy listed beside it with its net id below level 3, with that copy's health, which a mirror below level 3 doesn't take.
export function drawnRows(actors) {
  const legacy = new Map(actors.filter((a) => !a.mirror && a.health !== undefined).map((a) => [a.netid, a]));
  const mirrored = new Set(actors.filter((a) => a.mirror).map((a) => a.netid));
  return actors.filter((a) => a.mirror || !mirrored.has(a.netid))
    .map((a) => (a.mirror && legacy.has(a.netid) ? { ...a, health: legacy.get(a.netid).health } : a));
}

// [Kaori-Chani] How far east of a client's drill the server's is, 0 when either holds none.
export function drillLag(server, client) {
  const s = server.find(isDrill), c = client.find(isDrill);
  return s && c ? s.x - c.x : 0;
}

// [Kaori-Chani] How many FuaThingBurrow commands a server's netcap holds, for any client.
export function burrowSends(text, names) {
  return countByName(parseCapture(text), names).SVC2_FUATHINGBURROW || 0;
}

// [Kaori-Chani] The server's own line on its sends: at level 3 a client holds the drill only as a mirror the snapshot places, so no burrow command goes out.
export function judgeSends(label, level, sent) {
  if (level < 3) return null;
  return sent ? `FAIL ${label} sends: the server sent ${sent} FuaThingBurrow at level 3` : `PASS ${label} sends: no burrow command at level 3`;
}

export async function judgeNetplay(set, label, { map, config = {} }) {
  const sc = set.server.c;
  const level = snapLevel(config);
  const drawnOf = async (c) => drawnRows(await actorsOf(c, { mirrors: 1 }));
  // [Kaori-Chani] The server's netcap runs from before the drill is fired, so a joiner's copy of the run is counted too.
  const capFile = path.join(os.tmpdir(), `fua-netburrow-${label.replace(/\W+/g, "-")}.netcap`).replace(/\\/g, "/");
  fs.rmSync(capFile, { force: true });
  if (level >= 3) await cap.exec(sc, `fua_netcap_start "${capFile}"`);
  let joinedLate = "";
  if (MAPS[map].lateJoin) {
    // [MGOOOOOO] The drill is fired a second into the join, so it is digging while the joiner connects and takes its full update.
    const joining = addClient(set, { role: "player" });
    await cap.waitTics(sc, 35);
    await cap.exec(sc, "puke 1");
    await joining;
    // [MGOOOOOO] The 30-second dig outlasts a join, but a joiner that arrived with the drill already out tested nothing.
    const drill = (await actorsOf(sc)).find(isDrill);
    if (!drill || drill.x > 584) joinedLate = `the joiner arrived with the drill ${drill ? `already out at x ${drill.x.toFixed(1)}` : "gone"}`;
  }
  else await cap.exec(sc, "puke 1");
  // [MGOOOOOO] The joined drill is read as soon as the server's is out past x 650 and flying, the bouncer 20 tics after its bounce, the rest once their drills have ended.
  const midFlight = !!MAPS[map].lateJoin || !!MAPS[map].flyingBack;
  const dig = [];
  let ticsAtDig = null;
  let lags = null;
  let traces = null;
  if (MAPS[map].traced) traces = await traceCopies(sc, set.clients.map((c) => c.c), drawnOf, MAPS[map]);
  else if (MAPS[map].flyingOut) {
    lags = await worstLags(sc, set.clients.map((c) => c.c), drawnOf, 580, 800);
    await cap.waitTics(sc, 60);
  }
  else if (MAPS[map].flyingBack) await cap.waitTics(sc, 20);
  else if (midFlight) {
    await cap.waitTics(sc, 35);
    ticsAtDig = await Promise.all([sc, ...set.clients.map((c) => c.c)].map(ticOf));
    const digging = [await actorsOf(sc), ...(await Promise.all(set.clients.map((c) => drawnOf(c.c))))];
    for (const [i, c] of set.clients.entries()) {
      const faults = judgeCopies(digging[0], digging[i + 1], MAPS[map].spawn.map(([cls]) => cls), DIG_UNITS);
      if (faults.length) dig.push(`${c.role} player ${c.player} while digging: ${faults.join("; ")}`);
    }
    await waitServerDrillPast(sc, 650);
  }
  else await cap.waitTics(sc, 105);
  const reads = [await actorsOf(sc), ...(await Promise.all(set.clients.map((c) => drawnOf(c.c))))];
  if (level >= 3) await cap.exec(sc, "fua_netcap_stop");
  const ticsAtEnd = ticsAtDig ? await Promise.all([sc, ...set.clients.map((c) => c.c)].map(ticOf)) : null;
  // [MGOOOOOO] How many tics machine k ran since the dig was read, beside the server's.
  const ran = (k) => (ticsAtDig && ticsAtDig[k] !== null && ticsAtEnd[k] !== null ? ` (it ran ${ticsAtEnd[k] - ticsAtDig[k]} tics since the dig read, the server ${ticsAtEnd[0] - ticsAtDig[0]})` : "");
  const server = reads[0];
  const classes = MAPS[map].spawn.map(([cls]) => cls);
  const lines = [];
  let failed = 0;
  const own = [...(joinedLate ? [joinedLate] : []), ...dig, ...judgeServer(map, server)];
  lines.push(own.length ? `FAIL ${label} server: ${own.join("; ")}` : `PASS ${label} server: burrowed as offline`);
  if (own.length) failed++;
  const sends = judgeSends(label, level, level >= 3 ? burrowSends(fs.existsSync(capFile) ? fs.readFileSync(capFile, "utf8") : "", commandNames(fs.readFileSync(ENUMS, "utf8"))) : 0);
  if (sends) lines.push(sends);
  if (sends && sends.startsWith("FAIL")) failed++;
  for (const [i, c] of set.clients.entries()) {
    const faults = judgeCopies(server, reads[i + 1], classes, midFlight ? FLIGHT_UNITS : REST_UNITS, { frames: !!MAPS[map].buried });
    if (lags && lags[i] > FLIGHT_UNITS) faults.push(`as it flew out its drill trailed the server's by up to ${lags[i].toFixed(1)}`);
    if (traces) faults.push(...judgeTrace(traces[i]));
    const name = `${label} ${c.role} player ${c.player}`;
    lines.push(faults.length ? `FAIL ${name}: ${faults.join("; ")}${ran(i + 1)}` : `PASS ${name}: where the server's are`);
    if (faults.length) failed++;
  }
  return { lines, failed };
}

// [Doruk-Aksoy] The snapshot at levels 2 and 3, where a client draws mirrors.
// [MGOOOOOO] And the traced maps on the snapshot at 100 ms, where a mirror extrapolates a ping past what the server's drill did.
export const CONFIGS = [
  { name: "snap", players: 1, observers: 1, serverCvars: SNAP_SERVER_CVARS },
  { name: "snap3", players: 1, observers: 1, serverCvars: { ...SNAP_SERVER_CVARS, fua_snap_nolegacy: 3 } },
  { name: "snap100", players: 1, observers: 1, lag: "100,100", serverCvars: SNAP_SERVER_CVARS, maps: TRACED },
];

runScenarioIfMain(import.meta.url, () => ({ name: "netburrow", wad: buildNetBurrowPk3(), maps: Object.keys(MAPS), configs: CONFIGS, judgeNetplay }), compareNetplay);
