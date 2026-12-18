// [Kaori-Chani] Speed-50 missiles fired at a barrel, a barrel's edge, a barrel rolling toward the
// gunner, a pillar's corner, a monster carrying a stuck dart and down at the floor, one whose
// script stops it bouncing off floors, one whose script lets it pass a barrel, down beside a
// step-up and onto a 3D floor, each where the box's floor stands above the centre's, level into a
// 3D floor's side, a 3D midtexture, an impassable one it passes and a door that shuts while it
// flies, with a lift rising and falling beside, the clients at
// 150 ms: exit 0 when no machine's copy of a missile in flight, read each tic, reaches more than 8
// units past its lane's target, a floor's where the server's struck it, nor stops short of the
// server's reach, as at level 3 a mirror flew past the targets, or slid along the floor, until the
// death record came, and every machine's carrier shows the dart's stick before its missile
// arrives, a legacy client judged only on seeing each lane's flight.
//
// usage:  node scenarios/netovershoot.mjs
import { UdmfMap, wad, mapLumps, pk3 } from "../src/udmf.mjs";
import { acsScripts, callSpecial, callFunc, ACSF, PCD, SCRIPT } from "../src/acs.mjs";
import { SPECIAL } from "../src/doomnums.mjs";
import { runScenarioIfMain, compareNetplay } from "../src/template.mjs";
import * as cap from "../src/capture.mjs";
import { addPlayerStarts, who, result } from "../src/netacs.mjs";
import { SNAP_SERVER_CVARS, LEGACY_SERVER_CVARS } from "../src/netplay.mjs";

export const GUNNER = "ZxRocketeer", GUNNER_ED = 20461, GUNNER_TID = 23;
// [Kaori-Chani] The floor lane's gunner, which fires its missile this many degrees down.
export const DIVER = "ZxDiver", DIVER_ED = 20465, DIVE_PITCH = 4;
// [Kaori-Chani] The unbounce lane's gunner, firing this many degrees down a missile whose class
// bounces off floors, and the passed lane's, whose missile's class stops at actors.
export const BOUNCER = "ZxBouncer", BOUNCER_ED = 20466, BOUNCE_PITCH = 2;
export const THRU_GUNNER = "ZxThruGunner", THRU_GUNNER_ED = 20467;
export const BOUNCE_ROCKET = "ZxBounceRocket", THRU_ROCKET = "ZxThruRocket";
// [Kaori-Chani] The flags the two missiles' scripts change, cleared and set, and how many tics into
// the flight, well before the server's meets the floor or the barrel.
export const UNBOUNCE_FLAG = "BOUNCEONFLOORS", THRU_FLAG = "THRUACTORS", FLAG_TICS = 3;
// [Kaori-Chani] The room's east wall, the passed lane's target, and its north wall.
export const EAST_X = 1536, ROOM_TOP = 2944;
// [Kaori-Chani] The step-up lane's strip, its floor this high, from STEP_X to STEP_END and its near
// edge PILLAR_GAP off the lane, so the missile's box meets its floor while the centre's is 0.
export const STEP_HEIGHT = 16, STEP_X = 256, STEP_END = 1400, STEP_WIDTH = 64;
// [Kaori-Chani] The 3D-floor lane's solid slab, from FFLOOR_BOTTOM to STEP_HEIGHT over the
// lane, its target sector tagged FFLOOR_TAG and its control sector outside the room.
export const FFLOOR_BOTTOM = 8, FFLOOR_TAG = 5, FFLOOR_HALF = 48, CONTROL_X = 1700;
// [Kaori-Chani] Where the level lanes' obstacles stand: a 3D slab from SIDE_BOTTOM to SIDE_TOP,
// SIDE_DEPTH deep, then a 3D midtexture's and a door's sectors, each OBSTACLE_DEPTH deep.
export const OBSTACLE_X = 1000, SIDE_DEPTH = 64, SIDE_BOTTOM = 8, SIDE_TOP = 128, SIDE_TAG = 6;
export const OBSTACLE_DEPTH = 16, MIDTEX = "MIDGRATE";
// [Kaori-Chani] The door shuts this many tics after the gunners wake, its ceiling lowered at once.
export const DOOR_TAG = 7, DOOR_TICS = 8;
// [Kaori-Chani] A lift off the lanes, rising and falling from the start, which moves a plane while
// the missiles fly.
export const LIFT_TAG = 8, LIFT_HEIGHT = 64, LIFT_X = 1400, LIFT_SIZE = 96;
export const ROCKET = "ZxSlowRocket", BARREL = "ZxBarrel", BARREL_ED = 20462;
// [Kaori-Chani] The missiles the judge reads, each a ZxSlowRocket in flight and death.
export const ROCKETS = [ROCKET, BOUNCE_ROCKET, THRU_ROCKET];
export const ROLLER = "ZxRollingBarrel", ROLLER_ED = 20463;
export const CARRIER = "ZxCarrier", CARRIER_ED = 20464, DART = "ZxStuckDart";
// [Kaori-Chani] The map spot the dart is fired from, a MapSpot.
export const DART_SPOT_TID = 24, MAP_SPOT = 9001;
export const ROCKET_RADIUS = 11, BARREL_RADIUS = 10, SPEED = 50;
// [Kaori-Chani] The sprite a missile flies in, the only one read, as a death stands where it hit.
export const FLY_SPRITE = "MISLA";
// [Kaori-Chani] Each lane's gunner faces east from x 128 toward its target, near x 1024.
export const GUNNER_X = 128, BARREL_X = 1024;
// [Kaori-Chani] The grazed barrel stands 16 off its lane, so the missile's box enters its 21-unit
// reach by 5 while its centre passes 6 beside the barrel's box.
export const GRAZE = 16;
// [Kaori-Chani] The pillar's west face, and its south face 6 off its lane, so the missile's box
// clips its corner by 5 while its centre crosses neither line.
export const PILLAR_X = 1000, PILLAR_GAP = 6, PILLAR_SIZE = 64;
// [Kaori-Chani] How fast the rolling barrel goes west once woken, in units a tic.
export const ROLL_SPEED = 4;
// [Kaori-Chani] The dart starts this far east of the carrier's east face, flying west at its
// speed, so it sticks there some tics after its mirror enters, behind the carrier from the gunner.
export const DART_GAP = 96, DART_SPEED = 16, DART_HEIGHT = 24;
// [Kaori-Chani] The gunners wake this many tics after the dart is fired, once its stick has reached
// the clients, as a level-3 stick arriving before its mirror is dropped.
export const WAKE_TICS = 20;
// [Kaori-Chani] The lanes by their y, each with its target's near edge, null for the rolling
// barrel's, which each read gives, and a floor's, which is where the server's missile struck, and
// its gunner where it isn't GUNNER.
export const LANES = [
  { name: "barrel", y: 256, edge: BARREL_X - BARREL_RADIUS },
  { name: "graze", y: 448, edge: BARREL_X - BARREL_RADIUS },
  { name: "rolling", y: 640, edge: null },
  { name: "pillar", y: 832, edge: PILLAR_X },
  { name: "carried", y: 1024, edge: BARREL_X - BARREL_RADIUS },
  { name: "floor", y: 1216, edge: null, struck: true, gunner: DIVER_ED },
  { name: "unbounce", y: 1408, edge: null, struck: true, gunner: BOUNCER_ED },
  { name: "passed", y: 1600, edge: EAST_X, gunner: THRU_GUNNER_ED },
  { name: "stepup", y: 1792, edge: null, struck: true, gunner: DIVER_ED },
  { name: "ffloor", y: 1984, edge: null, struck: true, gunner: DIVER_ED },
  { name: "ffside", y: 2176, edge: OBSTACLE_X },
  { name: "midtex", y: 2368, edge: OBSTACLE_X },
  { name: "midpass", y: 2560, edge: EAST_X },
  { name: "door", y: 2752, edge: OBSTACLE_X },
];
// [Kaori-Chani] How far off its lane's y a row still stands on it.
export const LANE_BAND = 64;
// [Kaori-Chani] How far past its target's near edge a missile's front may reach.
export const LIMIT = 8;
// [Kaori-Chani] How near the server's missile must come, as its last read in flight can be up to a
// tic's travel short, and how far short of that a client's may stop where the snapshot draws it.
export const APPROACH = 2 * SPEED, SHORT = SPEED + LIMIT;
// [Kaori-Chani] Whether the snapshot draws a client's missiles, so its reach is judged: a
// legacy client's own copy flies by legacy's timing, which isn't this port's to judge.
export const snapshotDraws = (config) => Number(config?.serverCvars?.fua_snap ?? 0) !== 0;
// [Kaori-Chani] Each machine's own tics read from the puke: the gunners wake 20 tics in, and the
// flights take about 18.
export const READ_TICS = 70;
export const LAG = "150,150";

const laneNamed = (name) => LANES.find((l) => l.name === name);

// [Kaori-Chani] The missiles do no damage, so the targets stand, the rolling barrel waits dormant
// until the wake, then rolls west, and the carrier carries the dart the puke fires at it.
export const DECORATE = `
Actor ${GUNNER} ${GUNNER_ED}
{
  Monster
  Radius 16
  Height 56
  Health 1000
  +LOOKALLAROUND
  States
  {
  Spawn:
    TROO A 2 A_Look
    Loop
  See:
    TROO F 1 A_SpawnProjectile("${ROCKET}", 32, 0, 0, CMF_AIMDIRECTION)
    TROO A -1
    Stop
  }
}

Actor ${DIVER} : ${GUNNER} ${DIVER_ED}
{
  States
  {
  See:
    TROO F 1 A_SpawnProjectile("${ROCKET}", 32, 0, 0, CMF_AIMDIRECTION, ${DIVE_PITCH})
    TROO A -1
    Stop
  }
}

Actor ${BOUNCER} : ${GUNNER} ${BOUNCER_ED}
{
  States
  {
  See:
    TROO F 1 A_SpawnProjectile("${BOUNCE_ROCKET}", 32, 0, 0, CMF_AIMDIRECTION, ${BOUNCE_PITCH})
    TROO A -1
    Stop
  }
}

Actor ${THRU_GUNNER} : ${GUNNER} ${THRU_GUNNER_ED}
{
  States
  {
  See:
    TROO F 1 A_SpawnProjectile("${THRU_ROCKET}", 32, 0, 0, CMF_AIMDIRECTION)
    TROO A -1
    Stop
  }
}

Actor ${ROCKET}
{
  Projectile
  Radius ${ROCKET_RADIUS}
  Height 8
  Speed ${SPEED}
  Damage 0
  States
  {
  Spawn:
    MISL A 1
    Loop
  Death:
    MISL B 8
    Stop
  }
}

Actor ${BOUNCE_ROCKET} : ${ROCKET}
{
  +${UNBOUNCE_FLAG}
  States
  {
  Spawn:
    MISL A 1
    MISL A 1 ACS_ExecuteAlways(2, 0)
  Fly:
    MISL A 1
    Loop
  }
}

Actor ${THRU_ROCKET} : ${ROCKET}
{
  States
  {
  Spawn:
    MISL A 1
    MISL A 1 ACS_ExecuteAlways(3, 0)
  Fly:
    MISL A 1
    Loop
  }
}

Actor ${BARREL} ${BARREL_ED}
{
  Radius ${BARREL_RADIUS}
  Height 42
  Health 1000
  +SOLID
  +SHOOTABLE
  +NODAMAGE
  +NOBLOOD
  States
  {
  Spawn:
    BAR1 AB 6
    Loop
  }
}

Actor ${ROLLER} ${ROLLER_ED}
{
  Monster
  -COUNTKILL
  Radius ${BARREL_RADIUS}
  Height 42
  Health 1000
  Speed 0
  +NODAMAGE
  +NOBLOOD
  States
  {
  Spawn:
    BAR1 A -1
    Stop
  Active:
    BAR1 A 1 A_ChangeVelocity(-${ROLL_SPEED}, 0, 0, CVF_REPLACE)
    Loop
  }
}

Actor ${CARRIER} ${CARRIER_ED}
{
  Monster
  -COUNTKILL
  Radius ${BARREL_RADIUS}
  Height 56
  Health 1000
  Speed 0
  +NODAMAGE
  +NOBLOOD
  States
  {
  Spawn:
    TROO A -1
    Stop
  }
}

Actor ${DART}
{
  Projectile
  Radius 4
  Height 8
  Speed ${DART_SPEED}
  Damage 1
  +STICKY
  States
  {
  Spawn:
    BAL1 A -1
    Stop
  Stick:
    BAL1 B -1
    Stop
  Death:
    BAL1 E -1
    Stop
  }
}
`;

export const STRINGS = [DART, UNBOUNCE_FLAG, THRU_FLAG];

const ROOM = { heightfloor: 0, heightceiling: 256, texturefloor: "FLOOR4_8",
  textureceiling: "CEIL3_5", lightlevel: 192 };

// [Kaori-Chani] A missile's script changing one of its own flags, the missile its activator.
const flagScript = (number, flag, on) => ({ number, type: SCRIPT.CLOSED,
  code: [PCD.DELAYDIRECT, FLAG_TICS - 1,
    ...callFunc(ACSF.SetActorFlag, [0, STRINGS.indexOf(flag), on]), PCD.DROP, PCD.TERMINATE] });

// [Kaori-Chani] Puked on the server once every client is in: the dart is fired west at the carrier,
// then the lift starts and the gunners wake, each sees a player and fires once, the rolling barrel
// starts and the door shuts; two missiles run their own scripts in flight.
export const SCRIPTS = [
  { number: 1, type: SCRIPT.CLOSED,
    code: [...[DART_SPOT_TID, STRINGS.indexOf(DART), 128, DART_SPEED * 8, 0, 0, 0]
      .flatMap((v) => [PCD.PUSHNUMBER, v]), PCD.SPAWNPROJECTILE, PCD.DELAYDIRECT, WAKE_TICS,
    ...callSpecial(SPECIAL.Plat_PerpetualRaise, [LIFT_TAG, 32, 35]),
    ...callSpecial(SPECIAL.Thing_Activate, [GUNNER_TID]), PCD.DELAYDIRECT, DOOR_TICS,
    ...callSpecial(SPECIAL.Ceiling_LowerInstant, [DOOR_TAG, 0, ROOM.heightceiling / 8]),
    PCD.TERMINATE] },
  flagScript(2, UNBOUNCE_FLAG, 0),
  flagScript(3, THRU_FLAG, 1),
];

export function buildOvershootMap() {
  const m = new UdmfMap();
  const room = m.room(0, 0, EAST_X, ROOM_TOP, ROOM,
    () => ({ side: { texturemiddle: "STARTAN2" } }));
  const pillarY = laneNamed("pillar").y + PILLAR_GAP;
  m.block(PILLAR_X, pillarY, PILLAR_X + PILLAR_SIZE, pillarY + PILLAR_SIZE,
    { ...ROOM, heightfloor: 256 }, room, () => ({ texturebottom: "STARTAN2" }));
  const stepY = laneNamed("stepup").y + PILLAR_GAP;
  m.block(STEP_X, stepY, STEP_END, stepY + STEP_WIDTH, { ...ROOM, heightfloor: STEP_HEIGHT }, room,
    () => ({ texturebottom: "STARTAN2" }));
  const slabY = laneNamed("ffloor").y;
  m.block(STEP_X, slabY - FFLOOR_HALF, STEP_END, slabY + FFLOOR_HALF, { ...ROOM, id: FFLOOR_TAG },
    room);
  // [Kaori-Chani] The slab's control sector, its floor and ceiling the slab's bottom and top.
  m.room(CONTROL_X, 0, CONTROL_X + 64, 64, { ...ROOM, heightfloor: FFLOOR_BOTTOM,
    heightceiling: STEP_HEIGHT }, (edge) => ({ side: { texturemiddle: "STARTAN2" },
    line: (edge === "west") ? { special: SPECIAL.Sector_Set3DFloor, arg0: FFLOOR_TAG, arg1: 1,
      arg2: 0, arg3: 255 } : {} }));
  const sideY = laneNamed("ffside").y;
  m.block(OBSTACLE_X, sideY - FFLOOR_HALF, OBSTACLE_X + SIDE_DEPTH, sideY + FFLOOR_HALF,
    { ...ROOM, id: SIDE_TAG }, room);
  // [Kaori-Chani] The tall slab's control sector, beside the first.
  m.room(CONTROL_X, 128, CONTROL_X + 64, 192, { ...ROOM, heightfloor: SIDE_BOTTOM,
    heightceiling: SIDE_TOP }, (edge) => ({ side: { texturemiddle: "STARTAN2" },
    line: (edge === "west") ? { special: SPECIAL.Sector_Set3DFloor, arg0: SIDE_TAG, arg1: 1,
      arg2: 0, arg3: 255 } : {} }));
  // [Kaori-Chani] A 3D midtexture standing on the floor across each midtexture lane, as its west
  // line, the pass lane's impassable, which lets a missile through.
  for (const [name, extra] of [["midtex", {}], ["midpass", { midtex3dimpassible: true }]]) {
    const y = laneNamed(name).y;
    const mid = () => ({ texturemiddle: MIDTEX });
    m.block(OBSTACLE_X, y - FFLOOR_HALF, OBSTACLE_X + OBSTACLE_DEPTH, y + FFLOOR_HALF, ROOM, room,
      (e) => ((e === "west") ? mid() : {}), (e) => ((e === "west") ? mid() : {}),
      (e) => ((e === "west") ? { midtex3d: true, dontpegbottom: true, ...extra } : {}));
  }
  const doorY = laneNamed("door").y;
  m.block(OBSTACLE_X, doorY - FFLOOR_HALF, OBSTACLE_X + OBSTACLE_DEPTH, doorY + FFLOOR_HALF,
    { ...ROOM, id: DOOR_TAG }, room, () => ({ texturetop: "STARTAN2" }));
  m.block(LIFT_X, 32, LIFT_X + LIFT_SIZE, 32 + LIFT_SIZE, { ...ROOM, heightfloor: LIFT_HEIGHT,
    id: LIFT_TAG }, room, () => ({ texturebottom: "STARTAN2" }));
  m.thing({ x: 448, y: 64, angle: 90, type: 1 });
  addPlayerStarts(m, [[640, 64], [832, 64], [1280, 64]]);
  for (const lane of LANES) {
    m.thing({ x: GUNNER_X, y: lane.y, angle: 0, type: lane.gunner ?? GUNNER_ED, id: GUNNER_TID,
      dormant: true });
  }
  m.thing({ x: BARREL_X, y: laneNamed("barrel").y, angle: 0, type: BARREL_ED });
  m.thing({ x: BARREL_X, y: laneNamed("graze").y + GRAZE, angle: 0, type: BARREL_ED });
  m.thing({ x: BARREL_X, y: laneNamed("passed").y, angle: 0, type: BARREL_ED });
  m.thing({ x: BARREL_X, y: laneNamed("rolling").y, angle: 180, type: ROLLER_ED, id: GUNNER_TID,
    dormant: true });
  const carried = laneNamed("carried").y;
  m.thing({ x: BARREL_X, y: carried, angle: 180, type: CARRIER_ED });
  m.thing({ x: BARREL_X + BARREL_RADIUS + DART_GAP, y: carried, height: DART_HEIGHT, angle: 180,
    type: MAP_SPOT, id: DART_SPOT_TID });
  return m;
}

export function buildOvershootPk3() {
  const behavior = acsScripts(SCRIPTS, STRINGS);
  return pk3([
    { name: "maps/MAP01.wad", data: wad(mapLumps("MAP01", buildOvershootMap(), { behavior })) },
    { name: "decorate.txt", data: DECORATE },
  ]);
}

// [Kaori-Chani] The lane a row stands on, by its y, null for none.
export function laneOf(r) {
  return LANES.find((l) => Math.abs(r.y - l.y) < LANE_BAND) || null;
}

// [Kaori-Chani] A lane's target's near edge in one read: its own, the rolling barrel's there, or
// a floor's, so its missile's centre is judged past its lane's x in `touches`, null without it.
export function edgeOf(lane, rows, touches = {}) {
  if (lane.edge !== null) return lane.edge;
  if (lane.struck)
    return (touches[lane.name] === undefined) ? null : touches[lane.name] + ROCKET_RADIUS;
  const r = (rows || []).find((a) => a.c === ROLLER);
  return r ? r.x - BARREL_RADIUS : null;
}

// [Kaori-Chani] How far past its lane's target the front of each missile in flight reaches in one
// read, by lane, a floor's struck where `touches` says.
export function pastIn(rows, touches = {}) {
  const past = {};
  for (const r of rows || []) {
    if (!ROCKETS.includes(r.c) || (r.sprite !== FLY_SPRITE)) continue;
    const lane = laneOf(r);
    const edge = lane ? edgeOf(lane, rows, touches) : null;
    if (edge === null) continue;
    const p = r.x + ROCKET_RADIUS - edge;
    past[lane.name] = (past[lane.name] === undefined) ? p : Math.max(past[lane.name], p);
  }
  return past;
}

// [Kaori-Chani] Where the server's missile struck each floor lane: its x in the first read that
// holds it out of its flying sprite, by lane, none for a lane it never did.
export function touchesOf(reads) {
  const touches = {};
  for (const rows of reads || []) {
    for (const r of rows || []) {
      const lane = laneOf(r);
      if (ROCKETS.includes(r.c) && (r.sprite !== FLY_SPRITE) && (lane?.struck === true)
        && (touches[lane.name] === undefined))
        touches[lane.name] = r.x;
    }
  }
  return touches;
}

// [Kaori-Chani] Each lane's furthest reach past its target over a flight's reads, null for none,
// and how many reads held its missile in flight.
export function furthest(reads, touches = {}) {
  const lanes = Object.fromEntries(LANES.map((l) => [l.name, { past: null, seen: 0 }]));
  for (const rows of reads) {
    for (const [name, p] of Object.entries(pastIn(rows, touches))) {
      const f = lanes[name];
      f.seen += 1;
      f.past = (f.past === null) ? p : Math.max(f.past, p);
    }
  }
  return lanes;
}

// [Kaori-Chani] A machine's faults by lane: no missile in flight, then, unless it's a client not
// `drawn`, one short of its target (the server's) or of the server's reach, or past over the limit.
export function overshootFaults(lanes, tics, server = null, drawn = true) {
  const faults = [];
  for (const { name } of LANES) {
    const { past, seen } = lanes[name];
    const reach = server ? server[name].past : null;
    if (!seen) faults.push(`the ${name} lane never showed ${ROCKET} in flight in ${tics} tics`);
    else if ((server !== null) && !drawn) continue;
    else if ((server === null) && (past < -APPROACH))
      faults.push(`the ${name} lane's ${ROCKET} came no nearer than ${(-past).toFixed(1)} units `
        + "short of its target");
    else if ((reach !== null) && (reach - past > SHORT))
      faults.push(`the ${name} lane's ${ROCKET} stopped ${(reach - past).toFixed(1)} units short `
        + `of the server's furthest reach, over the ${SHORT} allowed`);
    else if (past > LIMIT)
      faults.push(`the ${name} lane's ${ROCKET} reached ${past.toFixed(1)} units past its `
        + `target's near edge, over the ${LIMIT} allowed (${seen} reads held it)`);
  }
  return faults;
}

// [Kaori-Chani] The PASS and FAIL lines' margins: each named machine's furthest reach by lane.
export function frontsText(named) {
  const reach = (p) => ((p === null) ? "none" : p.toFixed(1));
  return named.map(([name, lanes]) => `${name} `
    + LANES.map((l) => `${l.name} ${reach(lanes[l.name].past)}`).join(", ")).join("; ");
}

// [Kaori-Chani] Whether a machine's carrier showed a stick in a read before the carried lane's
// missile came within a tic's travel of it, without which that lane judges no chain.
export function chainedBefore(reads) {
  for (const rows of reads) {
    const past = pastIn(rows).carried;
    if ((past !== undefined) && (past > -SPEED)) return false;
    if ((rows || []).some((r) => (r.c === CARRIER) && (r.stuck > 0))) return true;
  }
  return false;
}

// [Kaori-Chani] One machine's world.actors on each of its own tics, from the first read for `tics`.
async function readEachTic(c, tics) {
  const reads = [];
  let first = null, last = null;
  for (;;) {
    const reply = await c.rpc("world.actors", { limit: 100000, all: true });
    const t = reply?.tic;
    if (typeof t === "number" && t !== last) {
      if (first === null) first = t;
      last = t;
      reads.push(reply.actors || []);
      if (t - first >= tics) return reads;
    }
    await cap.sleep(5);
  }
}

export async function judgeNetplay(set, label, { config } = {}) {
  const drawn = snapshotDraws(config);
  const sc = set.server.c;
  const faults = [];
  await cap.exec(sc, "puke 1", { quietMs: 100 });
  const members = [set.server, ...set.clients];
  const reads = await Promise.all(members.map((m) => readEachTic(m.c, READ_TICS)));
  const touches = touchesOf(reads[0]);
  for (const lane of LANES.filter((l) => l.struck && (touches[l.name] === undefined)))
    faults.push(`${who(set.server)}: the ${lane.name} lane's missile never struck the floor`);
  const flights = reads.map((r) => furthest(r, touches));
  members.forEach((m, i) => {
    const server = (i === 0) ? null : flights[0];
    // [Kaori-Chani] A legacy client's carried lane isn't judged, so neither is its chain.
    if (((server === null) || drawn) && !chainedBefore(reads[i]))
      faults.push(`${who(m)}: the ${CARRIER} showed no stick before the carried lane's ${ROCKET} `
        + "arrived, so that lane's fixture is invalid");
    faults.push(...overshootFaults(flights[i], READ_TICS, server, drawn)
      .map((f) => `${who(m)}: ${f}`));
  });
  const r = result(label, faults, `no machine's ${ROCKET} in flight reached more than ${LIMIT} `
    + "units past its lane's target");
  return { ...r, line: `${r.line}; the furthest reach past each target: `
    + frontsText(members.map((m, i) => [who(m), flights[i]])) };
}

// [Kaori-Chani] Legacy as the control, where each client's own copy is blocked and only its
// flights are judged, then level 3.
export const CONFIGS = [
  { name: "legacy", players: 1, observers: 1, lag: LAG, serverCvars: LEGACY_SERVER_CVARS },
  { name: "snap3", players: 1, observers: 1, lag: LAG,
    serverCvars: { ...SNAP_SERVER_CVARS, fua_snap_nolegacy: 3 } },
];

runScenarioIfMain(import.meta.url, () => ({ name: "netovershoot", wad: buildOvershootPk3(),
  maps: ["MAP01"], configs: CONFIGS, judgeNetplay }), compareNetplay);
