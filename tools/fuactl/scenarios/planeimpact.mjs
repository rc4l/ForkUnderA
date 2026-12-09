// [MGOOOOOO] Missiles that end on a floor or ceiling they struck mid-tic (features/plane-impact): plain, steep, shallow, across both axes, on a tic's edge, a FastProjectile, a spent bouncer, a sticky one, a gravity lob, a death-state spawn, onto a ramp, and one whose step crossed onto a raised block, offline and hosted: exit 0 when each rests where its flight line first touched the plane (the block's where its step left it) and every client's copy rests where the server's does.
//
// usage:  node scenarios/planeimpact.mjs [port]
import { UdmfMap, wad, mapLumps, pk3 } from "../src/udmf.mjs";
import { acsScripts, callFunc, ACSF, PCD } from "../src/acs.mjs";
import { SPECIAL, THING } from "../src/doomnums.mjs";
import { runScenarioIfMain, compareOfflineAndOnline, MUTE } from "../src/template.mjs";
import { SNAP_SERVER_CVARS, LEGACY_SERVER_CVARS } from "../src/netplay.mjs";
import { snapLevel, drawnRows } from "./netburrow.mjs";
import * as cap from "../src/capture.mjs";

const ROOM = { heightfloor: 0, heightceiling: 256, texturefloor: "FLOOR4_8", textureceiling: "CEIL3_5", lightlevel: 192 };
const WALL = { texturemiddle: "STARTAN2" };
const STEP = { texturebottom: "STEP1", texturetop: "STARTAN2" };
const SPOT_TID = 10;
const HEIGHT = 8;
const RADIUS = 6;
const LOW_CEILING = 128;
// [MGOOOOOO] The raised block on MAP01, its top 32 high.
const BLOCK = { x0: 500, x1: 600, y0: 584, y1: 632, top: 32 };
// [MGOOOOOO] MAP03's ramp, rising a unit for every 4 east from 0 at x 512.
const RAMP_X = 512;
const rampAt = (x) => (x - RAMP_X) / 4;

// [MGOOOOOO] A lane: its class's name, its spot (x, y, z), its velocity a tic, and what sets it apart; stays keeps the place its step left it on the floor it struck (floor), as the spot it first touched that plane is off it.
const lane = (name, x, y, z, vel, more = {}) => ({ name, x, y, z, vel, ...more });

// [MGOOOOOO] Each map: its title, how it is built, its floor (or a ramp's height) and ceiling, and its lanes; each lane's contact is half a tic past a tic but OnTic's and Touch's.
export const MAPS = {
  MAP01: { title: "Floors", build: floorsMap, ceiling: 256, lanes: [
    lane("Rocket", 64, 32, 62.5, [12, 0, -5], { mark: true }),
    lane("OnTic", 64, 96, 60, [12, 0, -5], { onTic: true }),
    lane("Steep", 64, 160, 120, [8, 0, -16]),
    lane("Shallow", 64, 224, 31, [20, 0, -2]),
    lane("Fast", 64, 288, 100, [40, 0, -24], { fast: true }),
    lane("Bouncer", 64, 352, 62.5, [12, 0, -5], { props: "+BOUNCEONFLOORS\n  BounceCount 1" }),
    lane("Sticky", 64, 416, 62.5, [12, 0, -5], { props: "+STICKTOFLOORS" }),
    lane("Grenade", 64, 480, 40, [10, 0, 6], { gravity: 1, mark: true }),
    lane("Diagonal", 64, 544, 52.5, [9, -12, -5]),
    lane("Block", 310, 608, 108, [12, 0, -5], { stays: true, floor: BLOCK.top }),
  ] },
  MAP02: { title: "Ceilings", build: ceilingsMap, ceiling: LOW_CEILING, lanes: [
    lane("UpRocket", 64, 32, 57.5, [12, 0, 5], { mark: true, up: true }),
    lane("UpTouch", 64, 96, 56, [8, 0, 4], { up: true }),
    lane("UpSteep", 64, 160, 0, [8, 0, 16], { up: true }),
    lane("UpShallow", 64, 224, 89, [20, 0, 2], { up: true }),
    lane("UpFast", 64, 288, 50, [40, 0, 24], { fast: true, up: true }),
    lane("UpBouncer", 64, 352, 57.5, [12, 0, 5], { up: true, props: "+BOUNCEONCEILINGS\n  BounceCount 1" }),
    lane("UpSticky", 64, 416, 57.5, [12, 0, 5], { up: true, props: "+STICKTOCEILINGS" }),
    lane("UpLob", 64, 480, 40, [10, 0, 14], { up: true, gravity: 1, mark: true }),
  ] },
  MAP03: { title: "A ramp", build: rampMap, ceiling: 256, floorAt: rampAt, lanes: [
    lane("RampFast", 600, 64, 56.125, [40, 0, -16], { fast: true }),
    lane("RampRocket", 600, 128, 60.5, [12, 0, -4]),
  ] },
};

// [MGOOOOOO] One room, a raised block on the Block lane's path.
function floorsMap(m) {
  const r = m.room(0, 0, 1024, 640, ROOM, () => ({ side: WALL }));
  m.block(BLOCK.x0, BLOCK.y0, BLOCK.x1, BLOCK.y1, { ...ROOM, heightfloor: BLOCK.top }, r, () => ({ texturebottom: "STEP1" }));
}

// [MGOOOOOO] One room with a low ceiling.
function ceilingsMap(m) {
  m.room(0, 0, 1024, 512, { ...ROOM, heightceiling: LOW_CEILING }, () => ({ side: WALL }));
}

// [MGOOOOOO] A level west room and an east sector whose floor Plane_Align slopes from 0 at x 512 up to 128 at x 1024.
function rampMap(m) {
  const west = m.sector(ROOM), east = m.sector({ ...ROOM, heightfloor: 128 });
  m.wall(0, 0, 0, 256, west, WALL); m.wall(0, 256, RAMP_X, 256, west, WALL); m.wall(RAMP_X, 0, 0, 0, west, WALL);
  m.wall(RAMP_X, 256, 1024, 256, east, WALL); m.wall(1024, 256, 1024, 0, east, WALL); m.wall(1024, 0, RAMP_X, 0, east, WALL);
  m.opening(RAMP_X, 0, RAMP_X, 256, east, west, STEP, STEP, { special: SPECIAL.Plane_Align, arg0: 1 });
}

const floorOf = (map) => MAPS[map].floorAt || (() => 0);
const className = (l) => `ZXPlane${l.name}`;
const markName = (l) => `ZXPlane${l.name}Mark`;

// [MGOOOOOO] A FastProjectile's sub-step, as its Tick halves the step until neither axis passes the radius, each a fixed-point shift.
export function fastStep(vel) {
  let shift = 3;
  while (Math.abs(vel[0]) / 2 ** shift > RADIUS || Math.abs(vel[1]) / 2 ** shift > RADIUS) shift++;
  return vel.map((v) => Math.floor(v * 65536 / 2 ** shift) / 65536);
}

// [MGOOOOOO] A lane's flight stepped as the movers step it, a tic's XY then its Z and gravity (or a FastProjectile's sub-steps): where the step that took it past its plane left it on the plane, and where along that step its box first touched the plane.
export function flight(l, floorAt = () => 0, ceiling = 256) {
  const step = l.fast ? fastStep(l.vel) : [...l.vel];
  const planeAt = (x) => (l.up ? ceiling : l.floor ?? floorAt(x));
  const gap = (x, z) => (l.up ? planeAt(x) - (z + HEIGHT) : z - planeAt(x));
  let { x, y, z } = l;
  for (let n = 0; n < 1000; n++) {
    const from = { x, y, z };
    x += step[0]; y += step[1]; z += step[2];
    if (l.gravity && z > floorAt(x)) step[2] -= l.gravity;
    if (gap(x, z) >= (l.up ? 0 : 1e-9)) continue;
    const back = -gap(x, z) / (gap(from.x, from.z) - gap(x, z));
    const cx = x - (x - from.x) * back, cy = y - (y - from.y) * back;
    const rest = (px) => (l.up ? planeAt(px) - HEIGHT : planeAt(px));
    return { left: { x, y, z: rest(x) }, contact: { x: cx, y: cy, z: rest(cx) } };
  }
  throw new Error(`${l.name} never meets its plane`);
}

// [MGOOOOOO] Where a lane's missile must rest: where it first touched the plane, or where its step left it when it stays.
export function wantOf(map, l) {
  const f = flight(l, floorOf(map), MAPS[map].ceiling);
  return l.stays ? f.left : f.contact;
}

export function buildMap(map) {
  const m = new UdmfMap();
  MAPS[map].build(m);
  const floorAt = floorOf(map);
  MAPS[map].lanes.forEach((l, i) => m.thing({ x: l.x, y: l.y, height: l.z - floorAt(l.x), angle: 0, type: THING.MapSpot, id: SPOT_TID + i }));
  const [px, py] = map === "MAP03" ? [64, 32] : [960, 96];
  for (const [type, dy] of [[1, 0], [2, 64], [3, 128]]) m.thing({ x: px, y: py + dy, angle: 0, type });
  return m;
}

// [MGOOOOOO] A lane's class, its spawn setting its velocity, and its Death state spawning its mark where it ends when it has one.
function laneDecorate(l) {
  const base = l.fast ? "FastProjectile" : "ZXPlaneShot";
  // [MGOOOOOO] A FastProjectile's Tick runs no NoDelay action, so its velocity comes a tic after its spawn, on the same line.
  const setVel = `A_ChangeVelocity(${l.vel.join(", ")}, CVF_REPLACE)`;
  const fly = l.fast ? `BAL1 A 1\n    BAL1 A -1 ${setVel}` : `BAL1 A -1 NoDelay ${setVel}`;
  const own = [...(l.fast ? ["Projectile", `Radius ${RADIUS}`, `Height ${HEIGHT}`, "Damage 0"] : []), ...(l.gravity ? ["-NOGRAVITY", `Gravity ${l.gravity}`] : []), ...(l.props ? [l.props] : [])];
  const death = l.mark ? `  Death:\n    BAL1 A -1 A_SpawnItemEx("${markName(l)}", 0, 0, 0, 0, 0, 0, 0, SXF_NOCHECKPOSITION)\n    Stop\n` : l.fast ? "  Death:\n    BAL1 A -1\n    Stop\n" : "";
  const mark = l.mark ? `\nActor ${markName(l)} : ZXPlaneMark\n{\n}\n` : "";
  return `
Actor ${className(l)} : ${base}
{
  ${own.join("\n  ")}
  States
  {
  Spawn:
    ${fly}
    Stop
${death}  }
}
${mark}`;
}

export function decorate() {
  const lanes = Object.values(MAPS).flatMap((m) => m.lanes);
  return `
Actor ZXPlaneShot
{
  Projectile
  Radius ${RADIUS}
  Height ${HEIGHT}
  Damage 0
  States
  {
  Death:
    BAL1 A -1
    Stop
  }
}

Actor ZXPlaneMark
{
  +NOINTERACTION
  Radius 1
  Height 1
  States
  {
  Spawn:
    BAL2 A -1
    Stop
  }
}
${lanes.map(laneDecorate).join("")}`;
}

// [MGOOOOOO] Script 1, puked once the level is up (on the server online), spawns the map's missiles at their spots.
export function behavior(map) {
  const lanes = MAPS[map].lanes;
  const code = lanes.flatMap((_, i) => [...callFunc(ACSF.SpawnSpotForced, [i, SPOT_TID + i, 0, 0]), PCD.DROP]);
  return acsScripts([{ code: [...code, PCD.TERMINATE], open: false, number: 1 }], lanes.map(className), { enhanced: true });
}

export function buildPlaneImpactPk3() {
  const maps = Object.keys(MAPS);
  return pk3([
    ...maps.map((map) => ({ name: `maps/${map}.wad`, data: wad(mapLumps(map, buildMap(map), { behavior: behavior(map) })) })),
    { name: "decorate.txt", data: decorate() },
    { name: "mapinfo.txt", data: maps.map((map) => `map ${map} "${MAPS[map].title}"\n{\n}\n`).join("") },
  ]);
}

// [MGOOOOOO] How far a missile may rest from where it must, fixed point's rounding and no more.
export const REST_UNITS = 0.05;
// [MGOOOOOO] How far a client's copy may rest from the server's, as the legacy explosion command sends its place in whole units.
export const COPY_UNITS = 2;
// [MGOOOOOO] Long past the slowest lane's landing (the lob, 18 tics).
export const SETTLE_TICS = 70;

const at = (p) => `(${p.x.toFixed(2)}, ${p.y.toFixed(2)}, ${p.z.toFixed(2)})`;
const apart = (a, b) => Math.hypot(a.x - b.x, a.y - b.y, a.z - b.z);

// [MGOOOOOO] What is wrong with a map's missiles and marks: missing, still moving, or not where they must rest, a lob's body judged across only as it falls once dead and its mark holds the height.
export function judgeRests(map, actors) {
  const faults = [];
  for (const l of MAPS[map].lanes) {
    const want = wantOf(map, l);
    const where = l.stays ? "its step left it on the block" : "its flight line first touched the plane";
    for (const cls of [className(l), ...(l.mark ? [markName(l)] : [])]) {
      const a = actors.find((r) => r.c === cls);
      if (!a) { faults.push(`no ${cls}`); continue; }
      const w = l.gravity && cls === className(l) ? { ...want, z: a.z } : want;
      if (a.vx || a.vy || a.vz) faults.push(`${cls} still moving at ${at(a)}`);
      else if (apart(a, w) > REST_UNITS) faults.push(`${cls} rests at ${at(a)}, ${apart(a, w).toFixed(2)} from ${at(w)} where ${where}`);
    }
  }
  return faults;
}

// [MGOOOOOO] What is wrong with a client's copies against the server's.
export function judgeCopies(map, server, client) {
  const faults = [];
  for (const l of MAPS[map].lanes) for (const cls of [className(l), ...(l.mark ? [markName(l)] : [])]) {
    const s = server.find((r) => r.c === cls), c = client.find((r) => r.c === cls);
    if (!s || !c) { if (s) faults.push(`holds no ${cls}`); continue; }
    if (apart(s, c) > COPY_UNITS) faults.push(`its ${cls} rests at ${at(c)}, ${apart(s, c).toFixed(2)} from the server's at ${at(s)}`);
  }
  return faults;
}

const actorsOf = async (c, extra = {}) => (await c.rpc("world.actors", { limit: 100000, ...extra }))?.actors || [];

export async function judgeLaunch(c, inst, label) {
  const map = label.split(" ")[0];
  await cap.exec(c, "puke 1", { quietMs: 200 });
  await cap.waitTics(c, SETTLE_TICS);
  const faults = judgeRests(map, await actorsOf(c, { all: 1 }));
  return faults.length ? { line: `FAIL ${label}: ${faults.join("; ")}`, failed: 1 } : { line: `PASS ${label}: each rests where its flight line first touched the plane`, failed: 0 };
}

export async function judgeNetplay(set, label, { map, config = {} }) {
  const sc = set.server.c;
  const mirrors = snapLevel(config) > 0;
  const drawnOf = async (c) => drawnRows(await actorsOf(c, mirrors ? { mirrors: 1 } : {}), mirrors);
  await cap.exec(sc, "puke 1", { quietMs: 200 });
  await cap.waitTics(sc, SETTLE_TICS);
  const [server, ...clients] = [await actorsOf(sc), ...(await Promise.all(set.clients.map((c) => drawnOf(c.c))))];
  const own = judgeRests(map, server);
  const lines = [own.length ? `FAIL ${label} server: ${own.join("; ")}` : `PASS ${label} server: each rests where its flight line first touched the plane`];
  let failed = own.length ? 1 : 0;
  for (const [i, c] of set.clients.entries()) {
    const faults = judgeCopies(map, server, clients[i]);
    const name = `${label} ${c.role} player ${c.player}`;
    lines.push(faults.length ? `FAIL ${name}: ${faults.join("; ")}` : `PASS ${name}: where the server's are`);
    if (faults.length) failed++;
  }
  return { lines, failed };
}

export const SIDES = [{ name: "vk", launchCvars: { ...MUTE } }];

export const CONFIGS = [
  { name: "legacy", players: 1, observers: 0, serverCvars: LEGACY_SERVER_CVARS },
  { name: "snap", players: 1, observers: 0, serverCvars: SNAP_SERVER_CVARS },
];

runScenarioIfMain(import.meta.url, () => ({ name: "planeimpact", wad: buildPlaneImpactPk3(), maps: Object.keys(MAPS), sides: SIDES, configs: CONFIGS,
  judgeLaunch, judgeNetplay }), compareOfflineAndOnline);
