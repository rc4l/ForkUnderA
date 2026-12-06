// [MGOOOOOO] Sticky missiles (features/sticky) on actors walking and turning in either thinker order, lost, refused, enemies only, no stick without an impact, on walls, floors, ceilings and a fast projectile's wall, riding a lift, a door, a 3D floor and a polyobject, a bouncer's last bounce, a burrower's far wall, a point-blank spawn, DECORATE's and ACS's calls and a savegame: exit 0 when each does what its flags and calls say.
//
// usage:  node scenarios/sticky.mjs [port]
import { UdmfMap, wad, mapLumps, pk3 } from "../src/udmf.mjs";
import { callFunc, callSpecial, PCD } from "../src/acs.mjs";
import { SPECIAL, THING, ENGINE_THING } from "../src/doomnums.mjs";
import { runScenarioIfMain, compareEachLaunch, judgeCounter, holdWaitMs, MUTE } from "../src/template.mjs";
import * as cap from "../src/capture.mjs";
import { IN, OUT, STAY, PCD_MORE, spawn, fly, reached, forbidden, when, waits, actorX, actorY, actorZ, actorAngle, apartX, apartZ, handleOf, scriptChecks,
  countedBehavior, failedChecks } from "../src/countedactors.mjs";

export const COUNTER_CVAR = "zx_sticky_wrong";
// [MGOOOOOO] Bit n set when a map script's n-th check failed.
export const FAILURES_CVAR = "zx_sticky_failed";
const ROOM = { heightfloor: 0, heightceiling: 256, texturefloor: "FLOOR4_8", textureceiling: "CEIL3_5", lightlevel: 192 };
const WALL = { texturemiddle: "STARTAN2" };
const SPOT_TID = 10;
// [MGOOOOOO] The tid script 1 gives the map's n-th spawned actor.
const ACTOR_TID = 100;
const T = (n) => ACTOR_TID + n;
const ONE = 65536;
const LIFT_TAG = 7;
const DOOR_TAG = 8;
const SLAB_TAG = 6;
const CONTROL_TAG = 9;

const EAST = "A_ChangeVelocity(16, 0, 0, CVF_REPLACE)";
const NORTH = "A_ChangeVelocity(0, 16, 0, CVF_REPLACE)";
const DOWN = "A_ChangeVelocity(0, 0, -8, CVF_REPLACE)";
const UP = "A_ChangeVelocity(0, 0, 8, CVF_REPLACE)";
const turn = (tid, angle) => [PCD.PUSHNUMBER, tid, PCD.PUSHNUMBER, angle, PCD.SETACTORANGLE];

// [MGOOOOOO] Each map: its title, the actors puke 1 spawns at spots SPOT_TID.. (class, x, y, height over the floor), how it is built, and ACS run after the spawns.
export const MAPS = {
  // [MGOOOOOO] The first drill thinks before its walker and the second after its own: each is at its kept offset from the walker every tic, read by the walker's script.
  MAP01: { title: "On a walker, either order", spawn: [["ZXStick", 100, 128, 24], ["ZXStickWalker", 300, 128, 0], ["ZXStickWalker", 300, 384, 0], ["ZXStick", 100, 384, 24]],
    build: oneRoom, after: () => scriptChecks([{ delay: 25 }, onOffset(T(0), T(1), 35), onOffset(T(3), T(2), 35)]) },
  // [MGOOOOOO] Both stuck to their host's back; the host turned round, the turning one swings to its front and faces as it does, the other stays behind.
  MAP02: { title: "Turns with its host", spawn: [["ZXStickTurning", 100, 128, 24], ["ZXStickHost", 300, 128, 0], ["ZXStick", 100, 384, 24], ["ZXStickHost", 300, 384, 0]],
    build: oneRoom, after: () => scriptChecks([{ delay: 20 }, { words: apartX(T(0), T(1)), op: "<", want: 0 }, { words: apartX(T(2), T(3)), op: "<", want: 0 },
      { run: [...turn(T(1), ONE / 2), ...turn(T(3), ONE / 2)] }, { delay: 2 },
      { words: apartX(T(0), T(1)), op: ">", want: 0 }, { words: actorAngle(T(0)), op: "==", want: ONE / 2 }, { words: apartX(T(2), T(3)), op: "<", want: 0 }]) },
  // [MGOOOOOO] Hosts killed (and one removed) once all four stuck: into Stick.Lost, exploding without one, kept past death, and lost past death when the body is gone.
  MAP03: { title: "Host lost", spawn: [["ZXStickLostState", 100, 64, 24], ["ZXStickHost", 300, 64, 0], ["ZXStickLostExplodes", 100, 192, 24], ["ZXStickHost", 300, 192, 0],
    ["ZXStickPastDeath", 100, 320, 24], ["ZXStickHost", 300, 320, 0], ["ZXStickPastDeathGone", 100, 448, 24], ["ZXStickHost", 300, 448, 0]],
    build: oneRoom, after: () => scriptChecks([{ delay: 25 }, { run: [...callSpecial(SPECIAL.Thing_Damage, [T(1), 200000, 0]), ...callSpecial(SPECIAL.Thing_Damage, [T(3), 200000, 0]),
      ...callSpecial(SPECIAL.Thing_Damage, [T(5), 200000, 0]), ...callSpecial(SPECIAL.Thing_Remove, [T(7)])] }]) },
  // [MGOOOOOO] Explodes on a +STICKPROOF host, on a host when it sticks to walls alone, and under +STICKENEMIESONLY on its monster shooter's fellow monster, but sticks to a friendly one.
  MAP04: { title: "Refused", spawn: [["ZXStickExplodes", 100, 64, 24], ["ZXStickProofHost", 300, 64, 0], ["ZXStickWallsOnly", 100, 192, 24], ["ZXStickHost", 300, 192, 0],
    ["ZXStickShooterAlly", 100, 320, 0], ["ZXStickHost", 300, 320, 0], ["ZXStickShooterFoe", 100, 448, 0], ["ZXStickFriend", 300, 448, 0]], build: oneRoom },
  // [MGOOOOOO] One resting on the floor dies by its own A_Die, which is no impact; one stuck to a wall dies there and lets go.
  MAP05: { title: "No impact, no stick", spawn: [["ZXStickDies", 300, 128, 0], ["ZXStickThenDies", 900, 384, 64]], build: oneRoom },
  // [MGOOOOOO] A wall, the floor and the ceiling held still, a walls-only one exploding on the floor, one turned to face out of a wall, and a fast projectile's wall.
  MAP06: { title: "Walls, floor, ceiling", spawn: [["ZXStickWall", 900, 64, 64], ["ZXStickFloor", 300, 192, 64], ["ZXStickCeiling", 300, 320, 64],
    ["ZXStickWallsOnlyFloor", 500, 192, 64], ["ZXStickFace", 600, 400, 64], ["ZXStickFast", 900, 448, 64]], build: oneRoom },
  // [MGOOOOOO] On a lift's riser and a shut door's face: the lift raised 32 lifts the one, the door opened 252 lifts the other.
  MAP07: { title: "A lift and a door", spawn: [["ZXStickRide", 500, 128, 24], ["ZXStickRide", 500, 384, 32]], build: liftDoorMap,
    after: () => scriptChecks([{ delay: 20 }, { words: actorZ(T(0)), op: "==", want: 24 * ONE }, { words: actorZ(T(1)), op: "==", want: 32 * ONE },
      { run: [...callSpecial(SPECIAL.Floor_RaiseByValue, [LIFT_TAG, 64, 32]), ...callSpecial(SPECIAL.Door_Open, [DOOR_TAG, 64, 0])] }, { delay: 45 },
      { words: actorZ(T(0)), op: "==", want: 56 * ONE }, { words: actorZ(T(1)), op: "==", want: 284 * ONE }]) },
  // [MGOOOOOO] On a solid 3D floor's top and on its side: the slab raised 32 raises both.
  MAP08: { title: "A 3D floor", spawn: [["ZXStickRideFloor", 256, 128, 200], ["ZXStickRide", 100, 96, 100]], build: slabMap,
    after: () => scriptChecks([{ delay: 25 }, { words: actorZ(T(0)), op: "==", want: 128 * ONE }, { words: actorZ(T(1)), op: "==", want: 100 * ONE },
      { run: callSpecial(SPECIAL.FloorAndCeiling_RaiseByValue, [CONTROL_TAG, 64, 32]) }, { delay: 10 },
      { words: actorZ(T(0)), op: "==", want: 160 * ONE }, { words: actorZ(T(1)), op: "==", want: 132 * ONE }]) },
  // [MGOOOOOO] On a polyobject's face: the polyobject slid 64 east slides it too, a hair short of 448 as the fine cosine of 0 is just under one.
  MAP09: { title: "A polyobject", spawn: [["ZXStickRideNorth", 384, 200, 32]], build: polyMap,
    after: () => scriptChecks([{ delay: 20 }, { words: actorY(T(0)), op: "==", want: 376 * ONE },
      { run: callSpecial(SPECIAL.Polyobj_Move, [1, 64, 0, 64]) }, { delay: 30 }, { words: actorX(T(0)), near: ONE, want: 448 * ONE }]) },
  // [MGOOOOOO] A bouncer sticks where its last bounce would have ended it, a burrower to the far wall it cannot pass, and one fired point-blank into a wall where it spawned.
  MAP10: { title: "Bounce, burrow, point-blank", spawn: [["ZXStickBouncer", 400, 64, 64], ["ZXStickBurrower", 496, 384, 64], ["ZXStickShooterBlank", 500, 256, 0]],
    build: twoRooms },
  // [MGOOOOOO] From ACS a decoration stuck 32 ahead of and 16 over its host, read, found, refused twice and let go; from DECORATE a no-interaction follower stuck over a walker, and a drill let go and stuck again.
  MAP11: { title: "From DECORATE and ACS", spawn: [["ZXStickPlain", 200, 128, 0], ["ZXStickHost", 300, 128, 0], ["ZXStickWalkerParent", 300, 384, 0],
    ["ZXStickRestick", 900, 256, 64], ["ZXStickRideFloor", 500, 448, 64]], build: oneRoom, after: () => scriptChecks(acsChecks()) },
  // [MGOOOOOO] Saved and loaded halfway through a 90-tic hold on a walker: the stick, its offset and its tics survive.
  MAP12: { title: "Saved and loaded", spawn: [["ZXStickSaved", 100, 128, 24], ["ZXStickWalker", 300, 128, 0]], build: oneRoom,
    after: () => scriptChecks([{ delay: 25 }, onOffset(T(0), T(1), 90)]) },
};

// [MGOOOOOO] A hold of drill on host for tics, against the offset fua_StickInfo says the engine keeps, so a drill a tic behind its host fails it.
function onOffset(drill, host, tics) {
  const kept = (what) => callFunc(STICKY_ACS.Info, [handleOf(drill), what]);
  return { hold: [drill, host, tics], against: [kept(INFO.OffsetX), kept(INFO.OffsetY), kept(INFO.OffsetZ)] };
}

// [MGOOOOOO] The sticky functions' and the query functions' numbers, fua_StickInfo's questions, and FQ_FUA_STUCKTO.
export const STICKY_ACS = { Stick: 24100, Unstick: 24101, Host: 24102, Info: 24103 };
const INFO = { StuckTo: 0, Line: 2, Sector: 3, OffsetX: 4, OffsetY: 5, OffsetZ: 6, Count: 7 };
const QUERY = { Create: 24040, Filter: 24043, Find: 24045, Found: 24047 };
const FQ_FUA_STUCKTO = 64;
const SAVE_MAP = "MAP12";

// [MGOOOOOO] MAP11's script, 30 tics after the spawns: the ACS stick, its reads, two refusals (a loop, the player's body), the query, the release; 70 later the drill stuck a second time.
function acsChecks() {
  const h = (n) => handleOf(T(n));
  const info = (n, what) => callFunc(STICKY_ACS.Info, [h(n), what]);
  const same = (a, b) => [...a, ...b, PCD_MORE.SUBTRACT];
  const q = [PCD.PUSHSCRIPTVAR, 10];
  return [
    { delay: 30 },
    { words: callFunc(STICKY_ACS.Stick, [h(0), h(1), 3, 32 * ONE, 0, 16 * ONE]), op: "==", want: 1 },
    { words: apartX(T(0), T(1)), op: "==", want: 32 * ONE },
    { words: apartZ(T(0), T(1)), op: "==", want: 16 * ONE },
    { words: same(callFunc(STICKY_ACS.Host, [h(0)]), h(1)), op: "==", want: 0 },
    { words: info(0, INFO.StuckTo), op: "==", want: 1 },
    { words: info(1, INFO.Count), op: "==", want: 1 },
    { words: callFunc(STICKY_ACS.Stick, [h(1), h(0)]), op: "==", want: 0 },
    { words: callFunc(STICKY_ACS.Stick, [handleOf(0), h(1)]), op: "==", want: 0 },
    { run: [...callFunc(QUERY.Create, []), PCD.ASSIGNSCRIPTVAR, 10] },
    { words: callFunc(QUERY.Filter, [q, FQ_FUA_STUCKTO, h(1)]), op: "==", want: 1 },
    { words: callFunc(QUERY.Find, [q, 300 * ONE, 128 * ONE, 0, 1024 * ONE]), op: "==", want: 1 },
    { words: same(callFunc(QUERY.Found, [q, 0]), h(0)), op: "==", want: 0 },
    { words: callFunc(STICKY_ACS.Unstick, [h(0)]), op: "==", want: 1 },
    { words: callFunc(STICKY_ACS.Host, [h(0)]), op: "==", want: 0 },
    { words: info(1, INFO.Count), op: "==", want: 0 },
    { words: callFunc(STICKY_ACS.Unstick, [h(0)]), op: "==", want: 0 },
    { words: info(4, INFO.StuckTo), op: "==", want: 3 },
    { words: info(4, INFO.Sector), op: "==", want: 0 },
    { words: info(4, INFO.Line), op: "==", want: -1 },
    { delay: 70 },
    { words: info(3, INFO.Line), op: ">", want: -1 },
    { words: info(3, INFO.StuckTo), op: "==", want: 2 },
  ];
}

function oneRoom(m) {
  m.room(0, 0, 1024, 512, ROOM, () => ({ side: WALL }));
}

// [MGOOOOOO] A west room to 512 and an east room from 576, 64 of solid wall between.
function twoRooms(m) {
  m.room(0, 0, 512, 512, ROOM, () => ({ side: WALL }));
  m.room(576, 0, 1024, 512, ROOM, () => ({ side: WALL }));
}

// [MGOOOOOO] A lift standing 64 high at x 600-700, y 64-192, and a shut door at x 600-700, y 320-448.
function liftDoorMap(m) {
  const room = m.room(0, 0, 1024, 512, ROOM, () => ({ side: WALL }));
  m.block(600, 64, 700, 192, { ...ROOM, heightfloor: 64, id: LIFT_TAG }, room, () => ({ texturebottom: "STEP1" }));
  m.block(600, 320, 700, 448, { ...ROOM, heightceiling: 0, id: DOOR_TAG }, room, () => ({ texturetop: "BIGDOOR2" }));
}

// [MGOOOOOO] A solid 3D floor from 96 to 128 over x 192-320, y 64-192, its control sector sealed away east.
function slabMap(m) {
  const room = m.room(0, 0, 512, 256, ROOM, () => ({ side: WALL }));
  m.block(192, 64, 320, 192, { ...ROOM, id: SLAB_TAG }, room);
  m.room(3000, 0, 3064, 64, { ...ROOM, heightfloor: 96, heightceiling: 128, id: CONTROL_TAG }, (edge) => ({ side: { texturemiddle: "COMPBLUE" },
    line: edge === "west" ? { special: SPECIAL.Sector_Set3DFloor, arg0: SLAB_TAG, arg1: 1, arg2: 0, arg3: 255 } : {} }));
}

// [MGOOOOOO] Polyobject 1, a 128 by 8 box, spawned across x 320-448 at y 384.
function polyMap(m) {
  m.room(0, 0, 768, 512, ROOM, () => ({ side: WALL }));
  const tpl = m.room(1024, 0, 1280, 256, ROOM, () => ({ side: WALL }));
  const side = { texturemiddle: "BIGDOOR1" };
  m.wall(1088, 124, 1216, 124, tpl, side, { special: SPECIAL.Polyobj_StartLine, arg0: 1 });
  m.wall(1216, 124, 1216, 132, tpl, side);
  m.wall(1216, 132, 1088, 132, tpl, side);
  m.wall(1088, 132, 1088, 124, tpl, side);
  m.thing({ x: 1152, y: 128, angle: 1, type: ENGINE_THING.PolyAnchor });
  m.thing({ x: 384, y: 384, angle: 1, type: ENGINE_THING.PolySpawn });
}

export const PLAYER = { x: 32, y: 32 };

export function buildMap(map) {
  const m = new UdmfMap();
  MAPS[map].build(m);
  MAPS[map].spawn.forEach(([, x, y, height], i) => m.thing({ x, y, height, angle: 0, type: THING.MapSpot, id: SPOT_TID + i }));
  m.thing({ ...PLAYER, angle: 0, type: 1 });
  return m;
}

// [MGOOOOOO] A sticky drill: radius 4, height 8, 1 damage, its flags and states.
function drill(name, body, states) {
  return `
Actor ${name}
{
  Projectile
  Radius 4
  Height 8
  Speed 16
  Damage 1
${body}
  States
  {
${states.join("\n")}
  }
}
`;
}

const HOLD = `  Hold:\n    BAL1 B -1\n    Stop`;
// [MGOOOOOO] Stuck to an actor and staying there, never exploding.
const onActor = (velocity = EAST) => [spawn(1, velocity), fly(), reached("Stick.Actor", "Hold"), HOLD, forbidden("Death")];
// [MGOOOOOO] Exploding where it struck, never sticking.
const explodes = (velocity = EAST) => [spawn(1, velocity), fly(), forbidden("Stick"), reached("Death")];
// [MGOOOOOO] Stuck to a wall and staying there.
const onWall = (velocity) => [spawn(1, velocity), fly(), reached("Stick.Wall", "Hold"), HOLD, forbidden("Death")];

// [MGOOOOOO] A shooter (not a monster, nor friendly) firing one drill east at once, counting it in first when counts is set.
const shooter = (name, missile, counts = false) => `
Actor ${name}
{
  States
  {
  Spawn:
${counts ? `    TNT1 A 0 NoDelay ${IN}\n` : ""}    TNT1 A 0 ${counts ? "" : "NoDelay "}A_CustomMissile("${missile}", 16, 0, 0, CMF_AIMDIRECTION)
    TNT1 A -1
    Stop
  }
}
`;

export const DECORATE = [
  drill("ZXStick", "  +STICKY", onActor()),
  drill("ZXStickTurning", "  +STICKY\n  +STICKFOLLOWANGLE", onActor()),
  drill("ZXStickLostState", "  +STICKY", [spawn(2, EAST), fly(), reached("Stick.Actor", "Hold"), HOLD, reached("Stick.Lost"), forbidden("Death")]),
  drill("ZXStickLostExplodes", "  +STICKY", [spawn(2, EAST), fly(), reached("Stick.Actor", "Hold"), HOLD, reached("Death")]),
  // [MGOOOOOO] Its host dies 25 tics in and it stuck by 13, so 45 tics stuck is a good while past the death.
  drill("ZXStickPastDeath", "  +STICKY\n  +STICKPASTDEATH", [spawn(2, EAST), fly(), reached("Stick.Actor", "Hold"), waits("Hold", "StuckTics > 45 && StuckTo == 1"),
    forbidden("Stick.Lost"), forbidden("Death")]),
  drill("ZXStickPastDeathGone", "  +STICKY\n  +STICKPASTDEATH", [spawn(2, EAST), fly(), reached("Stick.Actor", "Hold"), HOLD, reached("Stick.Lost"), forbidden("Death")]),
  drill("ZXStickExplodes", "  +STICKY", explodes()),
  drill("ZXStickWallsOnly", "  +STICKTOWALLS", explodes()),
  drill("ZXStickEnemiesAlly", "  +STICKY\n  +STICKENEMIESONLY", explodes(null)),
  drill("ZXStickEnemiesFoe", "  +STICKY\n  +STICKENEMIESONLY", onActor(null)),
  // [MGOOOOOO] A_CountdownArg on a 0 arg explodes a missile at once, by P_ExplodeMissile with nothing struck: no impact.
  drill("ZXStickDies", "  +STICKY\n  Damage 0", [spawn(1), `  Fly:\n    BAL1 A 5\n    BAL1 A 0 A_CountdownArg(0)\n${STAY}`, forbidden("Stick"), reached("Death")]),
  drill("ZXStickThenDies", "  +STICKY", [spawn(2, EAST), fly(), reached("Stick.Wall", "Pause"), `  Pause:\n    BAL1 A 5\n    BAL1 A 0 A_CountdownArg(0)\n${STAY}`, when("Death", "StuckTo == 0")]),
  drill("ZXStickWall", "  +STICKY", [spawn(2, EAST), fly(), reached("Stick.Wall", "Hold"), waits("Hold", "StuckTics > 20 && x > 1010 && StuckTo == 2"), forbidden("Death")]),
  drill("ZXStickFloor", "  +STICKY", [spawn(2, DOWN), fly(), reached("Stick.Floor", "Hold"), waits("Hold", "StuckTics > 20 && z == 0 && StuckTo == 3"), forbidden("Death")]),
  drill("ZXStickCeiling", "  +STICKY", [spawn(2, UP), fly(), reached("Stick.Ceiling", "Hold"), waits("Hold", "StuckTics > 20 && z == 248 && StuckTo == 4"), forbidden("Death")]),
  drill("ZXStickWallsOnlyFloor", "  +STICKTOWALLS", explodes(DOWN)),
  drill("ZXStickFace", "  +STICKY\n  +STICKFACESURFACE", [spawn(1, NORTH), fly(), when("Stick.Wall", "angle > 269 && angle < 271"), forbidden("Death")]),
  // [MGOOOOOO] A FastProjectile runs no NoDelay action, so this one counts itself in on its first tic's frame.
  drill("ZXStickFast : FastProjectile", "  +STICKY", [`  Spawn:\n    BAL1 A 0\n    BAL1 A 0 ACS_ExecuteAlways(2, 0)\n    BAL1 A 0 ${EAST}\n    Goto Fly`, fly(),
    reached("Stick.Wall", "Hold"), HOLD, forbidden("Death")]),
  drill("ZXStickRide", "  +STICKY", onWall(EAST)),
  drill("ZXStickRideNorth", "  +STICKY", onWall(NORTH)),
  drill("ZXStickRideFloor", "  +STICKY", [spawn(1, DOWN), fly(), reached("Stick.Floor", "Hold"), HOLD, forbidden("Death")]),
  // [MGOOOOOO] MAP10: off the east wall, then stuck to the west one where its second bounce would end it.
  drill("ZXStickBouncer", "  +STICKY\n  +BOUNCEONWALLS\n  BounceCount 2\n  BounceFactor 1.0\n  WallBounceFactor 1.0", [spawn(1, EAST), fly(), when("Stick.Wall", "x < 100"),
    forbidden("Death")]),
  drill("ZXStickBurrower", "  +STICKY\n  +CANBURROW\n  BurrowDistance 128", [spawn(2, EAST), fly(), reached("Burrow", "Dig"), `  Dig:\n${STAY}`, "  Burrow.Exit:\n    Goto Fly",
    when("Stick.Wall", "x > 1000"), forbidden("Death")]),
  // [MGOOOOOO] Its shooter counts it in, as one stuck at its spawn never runs its Spawn state, whose count would leave it counted in.
  drill("ZXStickBlank", "  +STICKY\n  Radius 12", [`  Spawn:\n    BAL1 A 0 NoDelay ${IN}\n    Goto Fly`, fly(), when("Stick.Wall", "x > 480"), forbidden("Death")]),
  // [MGOOOOOO] MAP11: off the east wall where it stuck first, then stuck to the west one.
  drill("ZXStickRestick", "  +STICKY", [spawn(2, EAST), fly(), `  Stick.Wall:\n    BAL1 A 0 A_JumpIf(x < 100, "Second")\n    BAL1 B 0 ${OUT}\n    BAL1 A 5\n    BAL1 A 0 A_fua_Unstick
    BAL1 A 0 A_JumpIf(StuckTo != 0, "Bad")\n    BAL1 A 0 A_ChangeVelocity(-16, 0, 0, CVF_REPLACE)\n    Goto Fly`, reached("Second"), forbidden("Bad"), forbidden("Death")]),
  drill("ZXStickSaved", "  +STICKY", [spawn(2, EAST), fly(), reached("Stick.Actor", "Hold"), waits("Hold", "StuckTics > 80 && StuckTo == 1"), forbidden("Death")]),
  shooter("ZXStickShooterAlly", "ZXStickEnemiesAlly"),
  shooter("ZXStickShooterFoe", "ZXStickEnemiesFoe"),
  shooter("ZXStickShooterBlank", "ZXStickBlank", true),
  `
Actor ZXStickHost
{
  Radius 16
  Height 56
  Health 100000
  +SOLID
  +SHOOTABLE
  +NOGRAVITY
  States
  {
  Spawn:
    TROO A -1
    Stop
  Death:
    TROO N -1
    Stop
  }
}

Actor ZXStickWalker : ZXStickHost
{
  States
  {
  Spawn:
    TROO A 1 A_ChangeVelocity(2, 0, 0, CVF_REPLACE)
    Loop
  }
}

Actor ZXStickProofHost : ZXStickHost
{
  +STICKPROOF
}

Actor ZXStickPlain
{
  Radius 8
  Height 8
  +NOGRAVITY
  States
  {
  Spawn:
    BAL1 A -1
    Stop
  }
}

// [MGOOOOOO] MAP11: a walker sending up a follower that sticks 64 over it, and counting it stuck.
Actor ZXStickWalkerParent : ZXStickHost
{
  States
  {
  Spawn:
    TROO A 0 NoDelay ${IN}
    TROO A 0 A_SpawnItemEx("ZXStickFollower", 0, 0, 0, 0, 0, 0, 0, SXF_SETMASTER)
  Walk:
    TROO A 1 A_ChangeVelocity(2, 0, 0, CVF_REPLACE)
    TROO A 0 A_JumpIf(StuckCount == 1, "Counted")
    Loop
  Counted:
    TROO A 0 ${OUT}
  Walking:
    TROO A 1 A_ChangeVelocity(2, 0, 0, CVF_REPLACE)
    Loop
  }
}

Actor ZXStickFollower
{
  Radius 4
  Height 8
  +NOINTERACTION
  States
  {
  Spawn:
    BAL1 A 0 NoDelay ${IN}
    BAL1 A 0 A_fua_Stick(AAPTR_MASTER, FUA_STICK_OFFSET, 0, 0, 64)
    Goto Hold
  Hold:
    BAL1 A 1 A_JumpIf(StuckTics > 10 && StuckTo == 1 && z == 64, "Held")
    Loop
  Held:
    BAL1 B 0 ${OUT}
    BAL1 B -1
    Stop
  }
}

Actor ZXStickFriend : ZXStickHost
{
  +FRIENDLY
}
`,
].join("");

export function behavior(map) {
  return countedBehavior({ counter: COUNTER_CVAR, failures: FAILURES_CVAR, spawn: MAPS[map].spawn, after: MAPS[map].after, spotTid: SPOT_TID, actorTid: ACTOR_TID });
}

export function buildStickyPk3(maps = Object.keys(MAPS)) {
  return pk3([
    ...maps.map((map) => ({ name: `maps/${map}.wad`, data: wad(mapLumps(map, buildMap(map), { behavior: behavior(map) })) })),
    { name: "decorate.txt", data: DECORATE },
    { name: "mapinfo.txt", data: maps.map((map) => `map ${map} "${MAPS[map].title}"\n{\n}\n`).join("") },
    { name: "cvarinfo.txt", data: `server int ${COUNTER_CVAR} = 0;\nserver int ${FAILURES_CVAR} = 0;\n` },
  ]);
}

// [MGOOOOOO] Actors and checks that never did the right thing, each counted in at spawn (or as a check starts) and out once it did.
export const COUNTER = { command: COUNTER_CVAR, label: "sticky missiles and checks that did not stick, hold, ride or let go right",
  pattern: `"${COUNTER_CVAR}" is "(-?\\d+)"`, ceiling: 0, floor: 0 };

// [MGOOOOOO] Past the slowest map: MAP11's checks 100 tics in, and MAP12's 90-tic hold after 25.
export const HOLD_TICS = 150;

// [MGOOOOOO] Offline launches set sv_nomonsters 1, which ACS's spawns would be refused under if a class were a monster.
export const SIDES = [{ name: "sticky", launchCvars: { ...MUTE, sv_nomonsters: 0 }, commands: ["puke 1"] }];

// [MGOOOOOO] Each map held while its actors and checks run, SAVE_MAP saved and loaded 45 tics in, then judged by its counter.
export async function judgeLaunch(c, inst, label) {
  const map = label.split(" ")[0];
  const exec = (text) => cap.exec(c, text, { quietMs: 400 });
  if (map === SAVE_MAP) {
    await cap.waitTics(c, 45);
    await exec("save fuactl_sticky.zds");
    await cap.waitTics(c, 5);
    await exec("load fuactl_sticky.zds");
    await cap.waitInLevel(c, undefined, { pressThrough: true });
  }
  await cap.waitTics(c, HOLD_TICS, { timeoutMs: holdWaitMs(HOLD_TICS) });
  const verdict = judgeCounter(map, await exec(COUNTER.command), COUNTER);
  const failures = Number(new RegExp(`"${FAILURES_CVAR}" is "(-?\\d+)"`).exec(await exec(FAILURES_CVAR))?.[1] ?? 0);
  // [MGOOOOOO] A failing map names its script's failed checks, by their order among its checks; the rest of the count is actors.
  return failures ? { ...verdict, line: `${verdict.line}; script checks failed: ${failedChecks(failures).join(", ")}` } : verdict;
}

runScenarioIfMain(import.meta.url, () => ({ name: "sticky", wad: buildStickyPk3(), maps: Object.keys(MAPS), sides: SIDES, judgeLaunch }), compareEachLaunch);
