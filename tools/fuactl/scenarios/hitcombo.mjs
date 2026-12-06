// [MGOOOOOO] Burrowing, sticky and polygon-hit projectiles together (features/burrow, features/sticky, features/hitshape): darts stuck to polygon dummies past a box's corner and on a flat side, drills coming out beside polygon dummies, sticky drills striking as they come out, the player's polygon body struck in the open, through a wall and from under a 3D floor, shootable projectiles' own polygon hit boxes, riders on a burrowing carrier, point-blank spawns into a door, a dummy, a wall, a horizon and a floor, saves mid-tunnel, morphs undone by death, and riders the player's autoaim and fall pass: exit 0 when each does what the three features' rules say together.
//
// usage:  node scenarios/hitcombo.mjs [port]
import { UdmfMap, wad, mapLumps, pk3 } from "../src/udmf.mjs";
import { callFunc, callSpecial, PCD, ACSF } from "../src/acs.mjs";
import { SPECIAL, THING } from "../src/doomnums.mjs";
import { runScenarioIfMain, compareEachLaunch, judgeCounter, holdWaitMs, MUTE } from "../src/template.mjs";
import * as cap from "../src/capture.mjs";
import { ensureCheat, CHEATS } from "../src/play.mjs";
import { IN, OUT, STAY, spawn, fly, reached, forbidden, when, waits, handleOf, scriptChecks, countedBehavior, failedChecks } from "../src/countedactors.mjs";

export const COUNTER_CVAR = "zx_hitcombo_wrong";
// [MGOOOOOO] Bit n set when a map script's n-th check failed.
export const FAILURES_CVAR = "zx_hitcombo_failed";
const ROOM = { heightfloor: 0, heightceiling: 256, texturefloor: "FLOOR4_8", textureceiling: "CEIL3_5", lightlevel: 192 };
const WALL = { texturemiddle: "STARTAN2" };
const SPOT_TID = 10;
// [MGOOOOOO] The tid script 1 gives the map's n-th spawned actor.
const ACTOR_TID = 100;
const T = (n) => ACTOR_TID + n;
const ONE = 65536;
const DEG = Math.PI / 180;
const DOOR_TAG = 8;
const SLAB_TAG = 6;
const CONTROL_TAG = 9;
const fx = (v) => Math.round(v * ONE);
const push = (...vals) => vals.flatMap((v) => [PCD.PUSHNUMBER, v]);
const APROP = { Health: 0, HitRadius: 50, HitSides: 62 };
const STICKY_ACS = { Info: 24103 };
const INFO = { OffsetX: 4, OffsetY: 5, OffsetZ: 6, Count: 7 };
const health = (tid) => [...push(tid, APROP.Health), PCD.GETACTORPROPERTY];
// [MGOOOOOO] The tid MAP10's mine takes once it sticks to the player.
const MINE_TID = 150;
const setPosition = (tid, x, y, z) => [...push(tid, fx(x), fx(y), fx(z), 0), PCD.SETACTORPOSITION, PCD.DROP];
// [MGOOOOOO] MorphActor's styles undoing a morph when the morphed body dies, the original dying too or living on.
const MRF = { UNDOBYDEATH: 0x200, UNDOBYDEATHSAVES: 0x800 };
const give = (strings, name) => [...push(strings.indexOf(name), 1), PCD.GIVEINVENTORY];
const kill = (tid) => callSpecial(SPECIAL.Thing_Damage, [tid, 100000, 0]);

// [MGOOOOOO] A number as DECORATE reads it, to four places.
const num = (v) => (Math.abs(v) < 5e-5 ? "0" : String(Number(v.toFixed(4))));
// [MGOOOOOO] A velocity of speed heading deg, with vz up.
const velocity = (deg, speed, vz = 0) => `A_ChangeVelocity(${num(speed * Math.cos(deg * DEG))}, ${num(speed * Math.sin(deg * DEG))}, ${num(vz)}, CVF_REPLACE)`;

// [MGOOOOOO] Where a shot heading deg starts: back units behind the point of its line nearest (tx, ty), which lies off units to the left of its heading.
export function startFor(tx, ty, deg, off, back) {
  const c = Math.cos(deg * DEG), s = Math.sin(deg * DEG);
  return [tx - off * s - back * c, ty + off * c - back * s];
}

// [MGOOOOOO] A path heading deg that crosses x = faceX at y = faceY, at its point with x = x0.
export function pathAt(faceX, faceY, deg, x0) {
  const c = Math.cos(deg * DEG), s = Math.sin(deg * DEG);
  return [x0, faceY + ((x0 - faceX) / c) * s];
}

// [MGOOOOOO] The far face of every 64-thick wall, the drills' way out, and the y a lane's level shots fly along.
const FAR = 576;
const LANE = 576;
const laneY = (k) => k * LANE;

// [MGOOOOOO] Beside the way out: a dummy 16 east of the far face and `below` south of where a drill heading `deg` crosses it.
const BESIDE_45 = { deg: 45, below: 19 };
const BESIDE_70 = { deg: 70, below: 18 };
const besideDummy = (y0, b) => [FAR + 16, y0 + 300 - b.below];
const besideStart = (y0, b, x0) => pathAt(FAR, y0 + 300, b.deg, x0);

// [MGOOOOOO] Each map: its title, the actors puke 1 spawns at spots SPOT_TID.. (class, x, y, height over the floor), how it is built, where the player starts, ACS run before and after the spawns, and `manual` for one played by hand.
export const MAPS = {
  // [MGOOOOOO] Darts against polygon dummies in eight rooms: an octagon's flat side, past an octagon's corner and a box's, straight at an octagon's and a box's corner, a fast dart past an octagon's corner, and a 16-sided wide hit box missed and struck.
  MAP01: { title: "Darts on polygons", build: (m) => rooms(m, 8), spawn: [
    ["ZXDummyOct", 300, 256, 0], ["ZXDartAxisOct", 100, 256, 24],
    ["ZXUntouchedOct", 576 + 256, 256, 0], ["ZXDartPastCorner", ...shift(576, startFor(256, 256, 45, 24, 200)), 24],
    ["ZXDummy", 1152 + 256, 256, 0], ["ZXDartCornerBox", ...shift(1152, startFor(256, 256, 45, 24, 200)), 24],
    ["ZXDummyOct", 1728 + 256, 256, 0], ["ZXDartDiagOct", ...shift(1728, startFor(256, 256, 45, 0, 200)), 24],
    ["ZXDummy", 2304 + 256, 256, 0], ["ZXDartDiagBox", ...shift(2304, startFor(256, 256, 45, 0, 200)), 24],
    ["ZXUntouchedOct", 2880 + 256, 256, 0], ["ZXFastPastCorner", ...shift(2880, startFor(256, 256, 45, 24, 200)), 24],
    ["ZXUntouchedWide", 3456 + 256, 256, 0], ["ZXDartPastCorner", ...shift(3456, startFor(256, 256, 45, 30, 200)), 24],
    ["ZXDummyWide", 4032 + 256, 256, 0], ["ZXDartCornerBox", ...shift(4032, startFor(256, 256, 45, 26, 200)), 24],
  ] },
  // [MGOOOOOO] Drills through a 64 wall: striking an octagon flush with the far face, passing an octagon's corner beside the way out where a box is struck (and the drill explodes in the open), exploding in the open beside the way out on a steep path, and a ripper passing an octagon's corner and ripping a box.
  MAP02: { title: "Drills beside polygons", build: (m) => lanes(m, 5), spawn: [
    ["ZXDummyOct", FAR + 16, laneY(0) + 256, 0], ["ZXDrillStrike", 496, laneY(0) + 256, 32],
    ["ZXUntouchedOct", ...besideDummy(laneY(1), BESIDE_45), 0], ["ZXDrillPast", ...besideStart(laneY(1), BESIDE_45, 480), 32],
    ["ZXDummy", ...besideDummy(laneY(2), BESIDE_45), 0], ["ZXDrillBeside", ...besideStart(laneY(2), BESIDE_45, 480), 32],
    ["ZXDummy", ...besideDummy(laneY(3), BESIDE_70), 0], ["ZXDrillBesideSteep", ...besideStart(laneY(3), BESIDE_70, 500), 32],
    ["ZXUntouchedOct", ...besideDummy(laneY(4), BESIDE_45), 0], ["ZXDrillRipper", ...besideStart(laneY(4), BESIDE_45, 480), 32],
    ["ZXDummy", ...rippedAt(laneY(4)), 0],
  ], after: () => scriptChecks([{ delay: 120 }, { words: health(T(6)), op: "<", want: 990 }]) },
  // [MGOOOOOO] Sticky drills: on an octagon flush with the far face and riding it, on a box beside the way out on a steep path, a walls-only one exploding there, one whose Burrow state is left once it sticks, and a dead end.
  MAP03: { title: "Sticky drills", build: (m) => { lanes(m, 4); lane(m, laneY(4), 192); }, spawn: [
    ["ZXWalkerOct", FAR + 16, laneY(0) + 256, 0], ["ZXStickyDrill", 496, laneY(0) + 256, 32],
    ["ZXDummy", ...besideDummy(laneY(1), BESIDE_70), 0], ["ZXStickyDrillSteep", ...besideStart(laneY(1), BESIDE_70, 500), 32],
    ["ZXDummyOct", FAR + 16, laneY(2) + 256, 0], ["ZXWallsDrill", 496, laneY(2) + 256, 32],
    ["ZXDummyOct", FAR + 16, laneY(3) + 256, 0], ["ZXStickyDrillDigs", 496, laneY(3) + 256, 32],
    ["ZXStickyDrillDeadEnd", 496, laneY(4) + 256, 32],
  ], after: () => scriptChecks([{ delay: 30 }, onOffset(T(1), T(0), 35)]) },
  // [MGOOOOOO] The player's body with a 24-radius 16-sided hit box: a dart past its corner sticks to the wall, one along an axis sticks at its flat side and rides it.
  MAP04: { title: "The player's polygon body", build: (m) => m.room(0, 0, 1600, 1024, ROOM, () => ({ side: WALL })), player: { x: 800, y: 512, angle: 180 },
    before: playerBody(), spawn: [["ZXDartPastPlayer", ...startFor(800, 512, 45, -32, 200), 24], ["ZXDartAtPlayer", 500, 512, 24]],
    after: () => scriptChecks([{ delay: 30 }, { run: callFunc(ACSF.SetActorVelocity, [0, 0, fx(6), 0, 0, 0]).concat(PCD.DROP) }, onOffset(T(1), 0, 35)]) },
  // [MGOOOOOO] A sticky drill through a wall into the player standing beside its far face: struck, stuck in the open and riding as the player moves off.
  MAP05: { title: "Through a wall into the player", build: (m) => { m.room(0, 0, 512, 1024, ROOM, () => ({ side: WALL })); m.room(FAR, 0, 1600, 1024, ROOM, () => ({ side: WALL })); },
    player: { x: 604, y: 512, angle: 180 }, before: playerBody(), spawn: [["ZXStickyDrillPlayer", 496, 512, 32]],
    after: () => scriptChecks([{ delay: 40 }, { words: health(0), op: "==", want: 9995 }, { run: callFunc(ACSF.SetActorVelocity, [0, fx(6), 0, 0, 0, 0]).concat(PCD.DROP) },
      onOffset(T(0), 0, 35)]) },
  // [MGOOOOOO] Drills up through a 3D floor into the feet of the player standing on it: one explodes over the slab, then a sticky one sticks over it and rides.
  MAP06: { title: "Up through a 3D floor", build: slabMap, player: { x: 256, y: 128, angle: 0 }, before: [...playerBody(), ...setPosition(0, 256, 128, 128)],
    spawn: [["ZXDrillUp", 256, 128, 16], ["ZXStickyDrillUp", 256, 128, 16]],
    after: () => scriptChecks([{ delay: 75 }, { words: health(0), op: "==", want: 9990 }, { run: callFunc(ACSF.SetActorVelocity, [0, fx(4), 0, 0, 0, 0]).concat(PCD.DROP) },
      onOffset(T(1), 0, 30)]) },
  // [MGOOOOOO] Shootable projectiles: a stuck mine's octagon missed past its corner and shot along an axis, a mine on a wall's far face struck by a drill coming out, a dart and a shootable mine riding a burrowing carrier through a wall (one on its back, one on its nose), and two shootable drills crossing inside a wall.
  MAP07: { title: "Shootable projectiles", build: shootableMap, strings: ["ZXSpot", "ZXPuff", "None"], spawn: [
    ["ZXMineShot", 800, laneY(0) + 192, 24],
    ["ZXMineWest", 800, laneY(1) + 192, 24], ["ZXDrillAtMine", 496, laneY(1) + 192, 26],
    ["ZXCarrier", 300, laneY(2) + 192, 20], ["ZXDartRider", 100, laneY(2) + 192, 24],
    ["ZXCarrier", 300, laneY(3) + 192, 20], ["ZXMineRider", 100, laneY(3) + 192, 24],
    ["ZXDrillCrossEast", 496, laneY(4) + 192, 24], ["ZXDrillCrossWest", 656, laneY(4) + 192, 24],
    // [MGOOOOOO] The mine thinks before its carrier, so it strikes the carrier's nose first rather than the carrier striking it.
    ["ZXMineHeadOn", 480, laneY(5) + 192, 24], ["ZXCarrier", 300, laneY(5) + 192, 20],
  ], after: (strings) => scriptChecks(mineShots(strings)) },
  // [MGOOOOOO] Fired point-blank: a sticky dart into a shut door that then opens, one into an octagon dummy, and a sticky drill into a wall it burrows.
  // [MGOOOOOO] The dummy is spawned before its shooter, so it thinks first and counts itself in before the dart strikes it.
  MAP08: { title: "Point-blank", build: pointBlankMap, spawn: [
    ["ZXShooterDoor", 500, laneY(0) + 128, 0], ["ZXDummyOct", 592, laneY(1) + 128, 0], ["ZXShooterActor", 564, laneY(1) + 128, 0],
    ["ZXShooterWall", 500, laneY(2) + 128, 0],
  ], after: () => scriptChecks([{ delay: 20 }, { run: callSpecial(SPECIAL.Door_Open, [DOOR_TAG, 64, 0]) }]) },
  // [MGOOOOOO] The player's own sticky drill, from the player-missile spawn, through a wall into an octagon dummy behind it.
  MAP09: { title: "The player fires through a wall", build: (m) => lane(m, 0), player: { x: 448, y: 256, angle: 0 }, strings: ["ZXFireStickyDrill"],
    spawn: [["ZXDummyOct", FAR + 16, 256, 0]], after: (strings) => scriptChecks([{ delay: 10 }, { run: [...push(strings.indexOf("ZXFireStickyDrill"), 1), PCD.GIVEINVENTORY] }]) },
  // [MGOOOOOO] A shootable mine stuck on the player's front, which the player's own bullet passes and their rocket flies past.
  MAP10: { title: "A mine on the player", build: (m) => m.room(0, 0, 1024, 512, ROOM, () => ({ side: WALL })), player: { x: 512, y: 256, angle: 180 },
    before: playerBody(), strings: ["ZXFireBullet", "ZXFireRocket"], spawn: [["ZXTurretMine", 200, 256, 0]],
    after: (strings) => scriptChecks([{ delay: 40 }, { run: [...push(strings.indexOf("ZXFireBullet"), 1), PCD.GIVEINVENTORY] }, { delay: 3 },
      { words: health(MINE_TID), op: "==", want: 10 }, { run: [...push(strings.indexOf("ZXFireRocket"), 1), PCD.GIVEINVENTORY] }]) },
  // [MGOOOOOO] Played on a netgame: the server makes a box dummy an octagon, which its clients are not told, and a sticky drill passes the corner the octagon trims, burrows the east wall and sticks past it, where each client's copy must follow it.
  MAP11: { title: "Held, then burrowed", manual: true, build: (m) => { m.room(0, 0, 1024, 1536, ROOM, () => ({ side: WALL })); m.room(1088, 0, 1600, 1536, ROOM, () => ({ side: WALL })); },
    player: { x: 64, y: 1400, angle: 0 }, spawn: [["ZXDummy", 200, 200, 0], ["ZXNetStickyDrill", ...startFor(200, 200, 45, 24, 150), 24]],
    after: [...push(T(0), APROP.HitSides, 8), PCD.SETACTORPROPERTY] },
  // [MGOOOOOO] Saved at tic 60 and loaded mid-combination: a dart on a carrier inside a wall, a steep sticky drill mid-tunnel beside a box, two shootable drills crossing inside a wall, a mine on the player's front that their bullet and rocket pass after the load, and a dart riding an octagon turned before the save and after it.
  // [MGOOOOOO] midRun: each burrower's spawn index and the x it must stand between, inside its wall, as the save is made.
  MAP12: { title: "Saved mid-combination", saveAt: 60, midRun: [[0, 512, 576], [3, 512, 576], [4, 512, 640], [5, 512, 640]],
    build: savedMap, player: { x: 512, y: laneY(3) + 256, angle: 180 }, before: playerBody(),
    strings: ["ZXFireBullet", "ZXFireRocket"], spawn: [
      ["ZXCarrier", 300, laneY(0) + 192, 20], ["ZXDartRider", 100, laneY(0) + 192, 24],
      ["ZXDummy", ...besideDummy(laneY(1), BESIDE_70), 0], ["ZXStickyDrillSteepLate", ...besideStart(laneY(1), BESIDE_70, 500), 32],
      ["ZXDrillCrossEastLate", 496, laneY(2) + 192, 24], ["ZXDrillCrossWestLate", 656, laneY(2) + 192, 24],
      ["ZXTurretMine", 200, laneY(3) + 256, 0],
      ["ZXDummyOct", 300, laneY(4) + 256, 0], ["ZXDartTurns", 100, laneY(4) + 256, 24],
    ], after: (strings) => scriptChecks([{ delay: 40 }, { run: turn(T(7), ONE / 4) }, { delay: 35 },
      { run: [...push(strings.indexOf("ZXFireBullet"), 1), PCD.GIVEINVENTORY] }, { delay: 3 }, { words: health(MINE_TID), op: "==", want: 10 },
      { run: [...push(strings.indexOf("ZXFireRocket"), 1), PCD.GIVEINVENTORY, ...turn(T(7), ONE / 2)] }, { delay: 2 },
      ...turnedChecks(T(8), T(7), 2)]) },
  // [MGOOOOOO] Morphed and unmorphed: a dart on an octagon monster rides the morphed one, counted on it, and the original again after; a mine on the player's front is passed by the morphed player's bullet and by the player's after.
  MAP13: { title: "Morphing hosts", build: morphMap, player: { x: 1088, y: 256, angle: 180 }, before: playerBody(),
    strings: ["ZXMorphedDummy", "ZXMorphedPlayer", "ZXFireBullet", ""], spawn: [["ZXMorphTarget", 300, 256, 0], ["ZXDartAtMorph", 100, 256, 24], ["ZXTurretMine", 776, 256, 0]],
    after: (strings) => scriptChecks(morphSteps(strings)) },
  // [MGOOOOOO] +STICKFOLLOWANGLE on polygon hosts turned by a script: on an octagon turned 45 and 180 degrees at its kept offset turned with it, a mine on a 16-gon turned round shot where it went and not where it was, and a dart facing out of an octagon turning with it.
  MAP14: { title: "Turning with polygon hosts", build: (m) => rooms(m, 3), strings: ["ZXSpot", "ZXPuff", "None"], spawn: [
    ["ZXDummyOct", 300, 256, 0], ["ZXDartTurns", 100, 256, 24],
    ["ZXDummyWide", 576 + 300, 256, 0], ["ZXMineTurns", 576 + 100, 256, 24],
    ["ZXDummyOct", 1152 + 300, 256, 0], ["ZXDartFaces", 1152 + 100, 256, 24],
  ], after: (strings) => scriptChecks(turnSteps(strings)) },
  // [MGOOOOOO] Morphs undone by death: a dart on a monster whose morph saves it rides the living original, a +STICKPASTDEATH dart stays on the corpse of one whose morph does not, and a mine on a morphed player saved by it is on the player's own body again.
  MAP15: { title: "Unmorphed by death", build: deathMorphMap, player: { x: 1088, y: 256, angle: 180 }, before: playerBody(),
    strings: ["ZXMorphedDummy", "ZXMorphedPlayer", ""], spawn: [
      ["ZXMorphTarget", 300, 256, 0], ["ZXDartAtMorph", 100, 256, 24],
      ["ZXMorphTargetMortal", 300, laneY(1) + 256, 0], ["ZXDartPastDeath", 100, laneY(1) + 256, 24],
      ["ZXTurretMine", 776, 256, 0],
    ], after: (strings) => scriptChecks(deathMorphSteps(strings)) },
  // [MGOOOOOO] The player fires point-blank (the player-missile spawn): a sticky dart into a shut door rides it as it opens, and one against a horizon, which its spawn destroys, never sticks.
  MAP16: { title: "The player point-blank", build: playerBlankMap, player: { x: 495, y: 128, angle: 0 }, strings: ["ZXFireDartDoor", "ZXFireDartHorizon"], spawn: [],
    after: (strings) => scriptChecks([{ delay: 10 }, { run: give(strings, "ZXFireDartDoor") }, { delay: 10 }, { run: callSpecial(SPECIAL.Door_Open, [DOOR_TAG, 64, 0]) },
      { delay: 10 }, { run: setPosition(0, 495, laneY(1) + 128, 0) }, { delay: 2 }, { run: give(strings, "ZXFireDartHorizon") }]) },
  // [MGOOOOOO] Fired steeply down beside a doorway that lowers the ceiling, its spawn step 7.5 east and 13 down to under the floor with its box over the doorway's line but its centre short of it: it sticks to the floor, not to that line.
  MAP17: { title: "Point-blank into the floor", build: (m) => doorLane(m, 0, 72, 0), spawn: [["ZXShooterDown", 502, 128, 0]] },
  // [MGOOOOOO] With autoaim on, a shootable mine stuck low on the player's front is passed by their aim, which finds the dummy beyond it.
  MAP18: { title: "Autoaim past a rider", console: ["autoaim 35"], build: (m) => m.room(0, 0, 1024, 512, ROOM, () => ({ side: WALL })),
    player: { x: 512, y: 256, angle: 180 }, before: playerBody(), strings: ["ZXFireBullet"], spawn: [["ZXDummy", 64, 256, 0], ["ZXTurretMineLow", 200, 256, 0]],
    after: (strings) => scriptChecks([{ delay: 40 }, { run: give(strings, "ZXFireBullet") }, { delay: 3 }, { words: health(MINE_TID), op: "==", want: 10 }]) },
  // [MGOOOOOO] A solid rider stuck just ahead of the player, who is pushed off a ledge toward it each tic: they fall to the floor below, standing on no part of their own body.
  MAP19: { title: "A solid rider off a ledge", build: ledgeMap, player: { x: 492, y: 256, angle: 0 }, before: playerBody(), spawn: [["ZXSolidRider", 300, 256, 0]],
    after: () => scriptChecks([{ delay: 10 }, ...Array.from({ length: 20 }, () => [{ run: pushEast(12) }, { delay: 1 }]).flat(), { delay: 2 },
      { words: [...push(0), PCD.GETACTORZ], op: "==", want: 0 }]) },
};

// [MGOOOOOO] The player's velocity set to speed east, keeping what they fall at.
function pushEast(speed) {
  return [...callFunc(ACSF.SetActorVelocity, [0, fx(speed), 0, callFunc(ACSF.GetActorVelZ, [0]), 0, 0]), PCD.DROP];
}

function shift(dx, [x, y]) {
  return [x + dx, y];
}

// [MGOOOOOO] The box the ripper rips, 120 along its path past the far face and 8 to its left.
function rippedAt(y0) {
  const h = Math.SQRT1_2, s = 120, off = 8;
  return [FAR + s * h - off * h, y0 + 300 + s * h + off * h];
}

// [MGOOOOOO] The player's body as the polygon cases hit it: a 24-radius 16-sided hit box and health to spare.
function playerBody() {
  return [...push(0, APROP.HitRadius, fx(24)), PCD.SETACTORPROPERTY, ...push(0, APROP.HitSides, 16), PCD.SETACTORPROPERTY, ...push(0, APROP.Health, 10000), PCD.SETACTORPROPERTY];
}

// [MGOOOOOO] A hold of a stuck actor on its host for tics, against the offset fua_StickInfo says the engine keeps.
function onOffset(stuck, host, tics) {
  const kept = (what) => callFunc(STICKY_ACS.Info, [handleOf(stuck), what]);
  return { hold: [stuck, host, tics], against: [kept(INFO.OffsetX), kept(INFO.OffsetY), kept(INFO.OffsetZ)] };
}

// [MGOOOOOO] A spot spawned (dx, dy) from actor at, 14 over the floor so its shots go 30 up, and a 20-damage shot from it at angle.
function shooting(strings) {
  const S = (name) => strings.indexOf(name);
  const spot = (at, tid, dx, dy) => [...callFunc(ACSF.SpawnForced, [S("ZXSpot"), [...push(at), PCD.GETACTORX, ...push(fx(dx)), PCD.ADD],
    [...push(at), PCD.GETACTORY, ...push(fx(dy)), PCD.ADD], fx(14), tid, 0]), PCD.DROP];
  const shoot = (tid, angle) => [...callFunc(ACSF.LineAttack, [tid, angle, 0, 20, S("ZXPuff"), S("None"), fx(300), 0, 0]), PCD.DROP];
  return { spot, shoot };
}

// [MGOOOOOO] MAP07's script: once the mine has stuck, a hitscan past its octagon's corner leaves its health whole, and one along an axis kills it.
function mineShots(strings) {
  const { spot, shoot } = shooting(strings);
  const mine = T(0);
  // [MGOOOOOO] A 45-degree line 12 off the mine's centre: inside its box's corner, outside its octagon of HitRadius 10.
  const [sx, sy] = startFor(0, 0, 45, 12, 60);
  return [{ delay: 30 }, { run: [...spot(mine, 900, sx, sy), ...shoot(900, ONE / 8)] }, { delay: 2 }, { words: health(mine), op: "==", want: 10 },
    { run: [...spot(mine, 901, -60, 0), ...shoot(901, 0)] }];
}

const turn = (tid, angle) => [...push(tid, angle), PCD.SETACTORANGLE];
const PCD_MATH = { SUBTRACT: 15, MULTIPLY: 16, DIVIDE: 17 };
// [MGOOOOOO] One actor's x or y less another's, and a stuck actor's kept offset (in its host's frame under +STICKFOLLOWANGLE).
const apart = (a, b, read) => [...push(a), read, ...push(b), read, PCD_MATH.SUBTRACT];
const kept = (stuck, what) => callFunc(STICKY_ACS.Info, [handleOf(stuck), what]);
const negated = (words) => [...push(0), ...words, PCD_MATH.SUBTRACT];

// [MGOOOOOO] Checks that a turning stuck actor sits at its kept offset turned quarter right angles with its host, as close as two roundings.
function turnedChecks(stuck, host, quarter) {
  const kx = kept(stuck, INFO.OffsetX), ky = kept(stuck, INFO.OffsetY);
  const [ex, ey] = [[kx, ky], [negated(ky), kx], [negated(kx), negated(ky)], [ky, negated(kx)]][quarter];
  return [{ words: [...apart(stuck, host, PCD.GETACTORX), ...ex, PCD_MATH.SUBTRACT], near: ONE / 16, want: 0 },
    { words: [...apart(stuck, host, PCD.GETACTORY), ...ey, PCD_MATH.SUBTRACT], near: ONE / 16, want: 0 }];
}

// [MGOOOOOO] MAP13's script: the monster and the player morphed 35 tics in, the dart counted on the morphed monster and riding it, the morphed player's bullet passing the mine; then both unmorphed and the same again.
function morphSteps(strings) {
  const S = (name) => strings.indexOf(name);
  const morph = (tid, player, monster) => [...push(tid, S(player), S(monster), 0, 0, S(""), S("")), PCD.MORPHACTOR, PCD.DROP];
  const unmorph = (tid) => [...push(tid, 1), PCD.UNMORPHACTOR, PCD.DROP];
  const bullet = [...push(S("ZXFireBullet"), 1), PCD.GIVEINVENTORY];
  const walk = (vx, vy) => callFunc(ACSF.SetActorVelocity, [T(0), fx(vx), fx(vy), 0, 0, 0]).concat(PCD.DROP);
  const bodyChecks = (vx, vy) => [{ words: kept(T(0), INFO.Count), op: "==", want: 1 }, { run: bullet }, { delay: 3 },
    { words: health(MINE_TID), op: "==", want: 10 }, { run: walk(vx, vy) }, onOffset(T(1), T(0), 15)];
  return [{ delay: 35 }, { run: [...morph(T(0), "", "ZXMorphedDummy"), ...morph(0, "ZXMorphedPlayer", "")] }, { delay: 3 }, ...bodyChecks(0, 4),
    { run: [...unmorph(T(0)), ...unmorph(0)] }, { delay: 3 }, ...bodyChecks(4, 0)];
}

// [MGOOOOOO] MAP15's script: once the darts and the mine have stuck, the monsters and the player morphed to be undone by death (the first monster and the player saved by it), killed, and each stick checked on the body it is on now.
function deathMorphSteps(strings) {
  const S = (name) => strings.indexOf(name);
  const morph = (tid, player, monster, style) => [...push(tid, S(player), S(monster), 0, style, S(""), S("")), PCD.MORPHACTOR, PCD.DROP];
  const saves = MRF.UNDOBYDEATH | MRF.UNDOBYDEATHSAVES;
  const walk = callFunc(ACSF.SetActorVelocity, [T(0), 0, fx(4), 0, 0, 0]).concat(PCD.DROP);
  return [{ delay: 35 }, { run: [...morph(T(0), "", "ZXMorphedDummy", saves), ...morph(T(2), "", "ZXMorphedDummy", MRF.UNDOBYDEATH), ...morph(0, "ZXMorphedPlayer", "", saves)] },
    { delay: 3 }, { run: [...kill(T(0)), ...kill(T(2)), ...kill(0)] }, { delay: 3 },
    { words: kept(T(0), INFO.Count), op: "==", want: 1 }, { words: kept(T(2), INFO.Count), op: "==", want: 1 }, { words: kept(0, INFO.Count), op: "==", want: 1 },
    { words: health(T(0)), op: ">", want: 0 }, { words: health(T(2)), op: "<", want: 1 }, { run: walk }, onOffset(T(1), T(0), 15)];
}

// [MGOOOOOO] MAP14's script: the first octagon turned 45 then 180 degrees, its dart checked at each; the 16-gon turned round and shot from where its mine was, then from where it went.
function turnSteps(strings) {
  const { spot, shoot } = shooting(strings);
  const k71 = [...kept(T(1), INFO.OffsetX), ...push(100), PCD_MATH.DIVIDE, ...push(71), PCD_MATH.MULTIPLY];
  return [{ delay: 25 }, { run: [...turn(T(0), ONE / 8), ...turn(T(4), ONE / 4)] }, { delay: 2 },
    // [MGOOOOOO] Turned 45 degrees from the west face, it sits on the octagon's south-west face, each axis 0.71 of its kept x.
    { words: [...apart(T(1), T(0), PCD.GETACTORX), ...k71, PCD_MATH.SUBTRACT], near: ONE / 2, want: 0 },
    { words: [...apart(T(1), T(0), PCD.GETACTORY), ...k71, PCD_MATH.SUBTRACT], near: ONE / 2, want: 0 },
    { run: turn(T(0), ONE / 2) }, { delay: 2 }, ...turnedChecks(T(1), T(0), 2),
    { run: turn(T(2), ONE / 2) }, { delay: 2 }, { run: [...spot(T(2), 902, -150, 0), ...shoot(902, 0)] }, { delay: 2 },
    { words: health(T(3)), op: "==", want: 10 }, { words: health(T(2)), op: "<", want: 990 }, { run: [...spot(T(2), 903, 150, 0), ...shoot(903, ONE / 2)] }];
}

// [MGOOOOOO] MAP12's rooms: a lane for the carrier, one for the steep drill, one with a 128 wall the drills cross in, the player's room and the turning dummy's.
function savedMap(m) {
  lane(m, laneY(0));
  lane(m, laneY(1));
  lane(m, laneY(2), 128);
  m.room(0, laneY(3), 1024, laneY(3) + 512, ROOM, () => ({ side: WALL }));
  m.room(0, laneY(4), 512, laneY(4) + 512, ROOM, () => ({ side: WALL }));
}

// [MGOOOOOO] MAP13's rooms: the monster's, and the player's with the turret.
function morphMap(m) {
  m.room(0, 0, 512, 512, ROOM, () => ({ side: WALL }));
  m.room(576, 0, 1600, 512, ROOM, () => ({ side: WALL }));
}

// [MGOOOOOO] MAP15's rooms: MAP13's, and a second monster's room north of the first.
function deathMorphMap(m) {
  morphMap(m);
  m.room(0, laneY(1), 512, laneY(1) + 512, ROOM, () => ({ side: WALL }));
}

// [MGOOOOOO] A west room, a doorway sector from 512 to 576 whose ceiling is at ceiling (0 for a shut door), and a room past it, 256 tall from y0.
function doorLane(m, y0, ceiling, tag) {
  const west = m.sector(ROOM), door = m.sector({ ...ROOM, heightceiling: ceiling, ...(tag ? { id: tag } : {}) }), east = m.sector(ROOM);
  m.wall(0, y0, 0, y0 + 256, west, WALL);
  m.wall(0, y0 + 256, 512, y0 + 256, west, WALL);
  m.opening(512, y0 + 256, 512, y0, west, door, { texturetop: "BIGDOOR2" }, { texturetop: "BIGDOOR2" });
  m.wall(512, y0, 0, y0, west, WALL);
  m.wall(512, y0 + 256, 576, y0 + 256, door, WALL);
  m.opening(576, y0 + 256, 576, y0, door, east, { texturetop: "BIGDOOR2" }, { texturetop: "BIGDOOR2" });
  m.wall(576, y0, 512, y0, door, WALL);
  m.wall(576, y0 + 256, 1088, y0 + 256, east, WALL);
  m.wall(1088, y0 + 256, 1088, y0, east, WALL);
  m.wall(1088, y0, 576, y0, east, WALL);
}

// [MGOOOOOO] MAP16's rooms: a shut door's lane, and a room whose east wall is a horizon.
function playerBlankMap(m) {
  doorLane(m, laneY(0), 0, DOOR_TAG);
  m.room(0, laneY(1), 512, laneY(1) + 256, ROOM, (edge) => ({ side: WALL, line: edge === "east" ? { special: SPECIAL.Line_Horizon } : {} }));
}

// [MGOOOOOO] MAP19's rooms: a ledge 64 high to x 512, the floor below it on to 1024.
function ledgeMap(m) {
  const ledge = m.sector({ ...ROOM, heightfloor: 64 }), below = m.sector(ROOM);
  m.wall(0, 0, 0, 512, ledge, WALL);
  m.wall(0, 512, 512, 512, ledge, WALL);
  m.opening(512, 512, 512, 0, ledge, below, {}, { texturebottom: "STARTAN2" });
  m.wall(512, 0, 0, 0, ledge, WALL);
  m.wall(512, 512, 1024, 512, below, WALL);
  m.wall(1024, 512, 1024, 0, below, WALL);
  m.wall(1024, 0, 512, 0, below, WALL);
}

// [MGOOOOOO] count rooms 512 square in a row, 64 apart.
function rooms(m, count) {
  for (let i = 0; i < count; i++) m.room(576 * i, 0, 576 * i + 512, 512, ROOM, () => ({ side: WALL }));
}

// [MGOOOOOO] A wall no burrow passes, so a drill flying on stays in its own lane.
const SEALED = { blockprojectiles: true };

// [MGOOOOOO] A west room to 512 and an east room from 512 + thick to 1088, 512 tall from y0, burrowed only through the wall between them.
function lane(m, y0, thick = 64) {
  m.room(0, y0, 512, y0 + 512, ROOM, (edge) => ({ side: WALL, line: edge === "east" ? {} : SEALED }));
  m.room(512 + thick, y0, 1088, y0 + 512, ROOM, (edge) => ({ side: WALL, line: edge === "west" ? {} : SEALED }));
}

function lanes(m, count) {
  for (let k = 0; k < count; k++) lane(m, laneY(k));
}

// [MGOOOOOO] A solid 3D floor from 96 to 128 over x 192-320, y 64-192, its control sector sealed away east.
function slabMap(m) {
  const room = m.room(0, 0, 1024, 512, ROOM, () => ({ side: WALL }));
  m.block(192, 64, 320, 192, { ...ROOM, id: SLAB_TAG }, room);
  m.room(3000, 0, 3064, 64, { ...ROOM, heightfloor: 96, heightceiling: 128, id: CONTROL_TAG }, (edge) => ({ side: { texturemiddle: "COMPBLUE" },
    line: edge === "west" ? { special: SPECIAL.Sector_Set3DFloor, arg0: SLAB_TAG, arg1: 1, arg2: 0, arg3: 255 } : {} }));
}

// [MGOOOOOO] One room for the stuck mine's shots, lanes with a 64 wall for the mine a drill strikes and for each carrier, and one with a 128 wall the shootable drills cross in.
function shootableMap(m) {
  m.room(0, laneY(0), 1024, laneY(0) + 384, ROOM, () => ({ side: WALL }));
  lane(m, laneY(1));
  lane(m, laneY(2));
  lane(m, laneY(3));
  lane(m, laneY(4), 128);
  lane(m, laneY(5));
}

// [MGOOOOOO] A west room, a shut door from 512 to 576 and a room past it; an open room with the dummy; a west room, a 64 wall and an east room.
function pointBlankMap(m) {
  const y0 = laneY(0);
  const west = m.sector(ROOM), door = m.sector({ ...ROOM, heightceiling: 0, id: DOOR_TAG }), east = m.sector(ROOM);
  m.wall(0, y0, 0, y0 + 256, west, WALL);
  m.wall(0, y0 + 256, 512, y0 + 256, west, WALL);
  m.opening(512, y0 + 256, 512, y0, west, door, { texturetop: "BIGDOOR2" }, { texturetop: "BIGDOOR2" });
  m.wall(512, y0, 0, y0, west, WALL);
  m.wall(512, y0 + 256, 576, y0 + 256, door, WALL);
  m.opening(576, y0 + 256, 576, y0, door, east, { texturetop: "BIGDOOR2" }, { texturetop: "BIGDOOR2" });
  m.wall(576, y0, 512, y0, door, WALL);
  m.wall(576, y0 + 256, 1088, y0 + 256, east, WALL);
  m.wall(1088, y0 + 256, 1088, y0, east, WALL);
  m.wall(1088, y0, 576, y0, east, WALL);
  m.room(0, laneY(1), 1088, laneY(1) + 256, ROOM, () => ({ side: WALL }));
  m.room(0, laneY(2), 512, laneY(2) + 256, ROOM, () => ({ side: WALL }));
  m.room(FAR, laneY(2), 1088, laneY(2) + 256, ROOM, () => ({ side: WALL }));
}

// [MGOOOOOO] Where the player starts when a map does not put them in a case: a room of their own off to the west.
const PARKED = { x: -256, y: 128, angle: 0 };

export function buildMap(map) {
  const m = new UdmfMap();
  MAPS[map].build(m);
  if (!MAPS[map].player) m.room(-384, 0, -128, 256, ROOM, () => ({ side: WALL }));
  MAPS[map].spawn.forEach(([, x, y, height], i) => m.thing({ x, y, height, angle: 0, type: THING.MapSpot, id: SPOT_TID + i }));
  const p = MAPS[map].player || PARKED;
  m.thing({ x: p.x, y: p.y, angle: p.angle, type: 1 });
  return m;
}

const HOLD = `  Hold:\n    BAL1 B -1\n    Stop`;

// [MGOOOOOO] An actor of the given body and states.
function actor(name, body, states) {
  return `
Actor ${name}
{
${body}
  States
  {
${states.join("\n")}
  }
}
`;
}

const DART = "  Projectile\n  Radius 4\n  Height 8\n  Speed 16\n  Damage (1)\n  +STICKY";
const DRILL = "  Projectile\n  Radius 4\n  Height 8\n  Speed 10\n  Damage (5)\n  +CANBURROW\n  BurrowDistance 256\n  BurrowExitTime 8";
const STICKY_DRILL = `${DRILL}\n  +STICKY`;
const MINE = "  Projectile\n  -NOBLOCKMAP\n  +SHOOTABLE\n  +NOBLOOD\n  +STICKY\n  Radius 6\n  Height 12\n  HitRadius 10\n  fua_HitSides 8\n  Health 10\n  PainChance 256\n  Speed 16\n  Damage (1)";
const CARRIER = "  Projectile\n  -NOBLOCKMAP\n  +SHOOTABLE\n  +NOBLOOD\n  +CANBURROW\n  Radius 8\n  Height 16\n  Health 100\n  Speed 4\n  Damage (1)\n  BurrowDistance 128";

// [MGOOOOOO] Stuck to an actor, offset as cond says, and staying there, never exploding nor sticking to a wall.
const onActor = (vel, cond = "StuckTo == 1") => [spawn(1, vel), fly(), when("Stick.Actor", cond, "Hold"), HOLD, forbidden("Stick.Wall"), forbidden("Death")];
// [MGOOOOOO] Past every actor, stuck to a wall as cond says.
const onWall = (vel, cond) => [spawn(1, vel), fly(), when("Stick.Wall", cond, "Hold"), HOLD, forbidden("Stick.Actor"), forbidden("Death")];

// [MGOOOOOO] A shooter (not a monster, nor friendly) firing one missile east at once from height up, pitch degrees up, counting it in need times first, as one stuck or burrowing at its spawn never runs its Spawn state.
// [MGOOOOOO] Its radius is how far its missile's spawn may step it forward.
const shooter = (name, missile, need = 1, { radius = 4, height = 32, pitch = 0 } = {}) => actor(name, `  Radius ${radius}\n  Height 16\n  +NOGRAVITY`, [
  `  Spawn:\n${Array.from({ length: need }, (_, i) => `    TNT1 A 0 ${i ? "" : "NoDelay "}${IN}`).join("\n")}\n    TNT1 A 0 A_CustomMissile("${missile}", ${height}, 0, 0, CMF_AIMDIRECTION, ${pitch})\n    TNT1 A -1\n    Stop`]);

// [MGOOOOOO] A dummy 16 wide and 56 high that no shot moves; one that must be hit counts out at its first pain (and walks east after it when it walks), one that must not counts in at each; a mortal one leaves a corpse.
function dummy(name, extra, { hit = true, walks = false, mortal = false } = {}) {
  const pain = hit ? `    TROO A 0 A_JumpIf(user_hit, "Hurt")\n    TROO A 0 A_SetUserVar("user_hit", 1)\n    TROO A 0 ${OUT}` : `    TROO A 0 ${IN}`;
  const hurt = walks ? "    TROO A 1 A_ChangeVelocity(2, 0, 0, CVF_REPLACE)\n    Loop" : "    TROO A -1\n    Stop";
  return actor(name, `  Radius 16\n  Height 56\n  Health 1000\n  Mass 100000\n  PainChance 256\n  +SOLID\n  +SHOOTABLE\n  +NOBLOOD\n  +DONTTHRUST\n${extra}  var int user_hit;`, [
    `  Spawn:\n${hit ? `    TROO A 0 NoDelay ${IN}\n` : ""}    TROO A -1\n    Stop`, `  Pain:\n${pain}`, `  Hurt:\n${hurt}`, ...(mortal ? ["  Death:\n    TROO M -1\n    Stop"] : [])]);
}

// [MGOOOOOO] A flight counted by nothing of its own, what it strikes judging it.
const go = (vel) => `  Spawn:\n    BAL1 A 0 NoDelay ${vel}\n    Goto Fly`;

// [MGOOOOOO] A flight that waits tics before it sets off, so it goes once what it meets is in place.
const later = (need, tics, vel) => `  Spawn:\n${Array.from({ length: need }, (_, i) => `    BAL1 A 0 ${i ? "" : "NoDelay "}${IN}`).join("\n")}\n    BAL1 A ${tics}\n    BAL1 A 0 ${vel}\n    Goto Fly`;

export const DECORATE = [
  dummy("ZXDummy", ""),
  dummy("ZXDummyOct", "  fua_HitSides 8\n"),
  dummy("ZXDummyWide", "  HitRadius 24\n  fua_HitSides 16\n"),
  dummy("ZXWalkerOct", "  fua_HitSides 8\n", { walks: true }),
  dummy("ZXUntouchedOct", "  fua_HitSides 8\n", { hit: false }),
  dummy("ZXUntouchedWide", "  HitRadius 24\n  fua_HitSides 16\n", { hit: false }),
  // [MGOOOOOO] MAP01: an octagon's flat side 20 from its centre with the dart's radius, so it stops within a sub-step of 20 short.
  actor("ZXDartAxisOct", DART, onActor(velocity(0, 16), "StuckOffsetX > -23 && StuckOffsetX <= -20")),
  actor("ZXDartPastCorner", DART, onWall(velocity(45, 16), "y > 500")),
  actor("ZXDartCornerBox", DART, onActor(velocity(45, 16))),
  // [MGOOOOOO] Straight down the diagonal: the octagon's face there is 20 out, 14.14 on each axis; the box's corner 20 on each.
  actor("ZXDartDiagOct", DART, onActor(velocity(45, 16), "StuckOffsetX < -14.1 && StuckOffsetX > -17.1 && StuckOffsetY < -14.1 && StuckOffsetY > -17.1")),
  actor("ZXDartDiagBox", DART, onActor(velocity(45, 16), "StuckOffsetX <= -20 && StuckOffsetX > -23 && StuckOffsetY <= -20 && StuckOffsetY > -23")),
  // [MGOOOOOO] A FastProjectile runs no NoDelay action, so this one counts itself in on its first tic's frame.
  actor("ZXFastPastCorner : FastProjectile", "  Radius 4\n  Height 8\n  Speed 40\n  Damage (1)\n  +STICKY", [
    `  Spawn:\n    BAL1 A 0\n    BAL1 A 0 ${IN}\n    BAL1 A 0 ${velocity(45, 40)}\n    Goto Fly`, fly(), when("Stick.Wall", "y > 500", "Hold"), HOLD, forbidden("Stick.Actor"), forbidden("Death")]),
  // [MGOOOOOO] MAP02: struck as it comes out flush with the dummy, exploding in the open.
  actor("ZXDrillStrike", DRILL, [spawn(1, velocity(0, 10)), fly(), when("Death", `x >= ${FAR} && x <= ${FAR + 16}`)]),
  actor("ZXDrillPast", DRILL, [spawn(1, velocity(45, 10)), fly(), when("Death", "x > 640")]),
  actor("ZXDrillBeside", DRILL, [spawn(1, velocity(45, 10)), fly(), when("Death", `x >= ${FAR}`)]),
  // [MGOOOOOO] Its blast goes off in the open beside the way out, so it reaches the dummy it struck.
  actor("ZXDrillBesideSteep", DRILL, [spawn(1, velocity(70, 10)), fly(), `  Death:\n    BAL1 A 0 A_Explode(20, 64, 0)\n    BAL1 A 0 A_JumpIf(x >= ${FAR}, "DeathOk")\n${STAY}`, reached("DeathOk")]),
  actor("ZXDrillRipper", `${DRILL}\n  +RIPPER`, [spawn(1, velocity(45, 10)), fly(), when("Death", "x > 640")]),
  // [MGOOOOOO] MAP03: stuck as it comes out, then riding the dummy it struck.
  actor("ZXStickyDrill", STICKY_DRILL, [spawn(1, velocity(0, 10)), fly(), when("Stick.Actor", `x >= ${FAR - 4}`, "Hold"), HOLD, forbidden("Death")]),
  actor("ZXStickyDrillSteep", STICKY_DRILL, [spawn(1, velocity(70, 10)), fly(), when("Stick.Actor", `x >= ${FAR}`, "Hold"), HOLD, forbidden("Death")]),
  actor("ZXWallsDrill", `${DRILL}\n  +STICKTOWALLS`, [spawn(1, velocity(0, 10)), fly(), forbidden("Stick"), when("Death", `x >= ${FAR}`)]),
  // [MGOOOOOO] Stuck as it comes out with no Stick state, it must not go on digging in its Burrow loop.
  actor("ZXStickyDrillDigs", STICKY_DRILL, [go(velocity(0, 10)), fly(), `  Burrow:\n    BAL1 C 1 A_JumpIf(StuckTo != 0, "StuckDigging")\n    Loop`, forbidden("StuckDigging"),
    forbidden("Death")]),
  actor("ZXStickyDrillDeadEnd", `${STICKY_DRILL}\n  +BURROWDEADENDS\n  BurrowDistance 128`, [spawn(1, velocity(0, 10)), fly(), reached("Burrow.DeadEnd"), forbidden("Stick"),
    forbidden("Death")]),
  // [MGOOOOOO] MAP04: the player's 16-sided box reaches 28 with the dart's radius on its flat sides and diagonals.
  actor("ZXDartPastPlayer", DART, onWall(velocity(45, 16), "y > 1010")),
  actor("ZXDartAtPlayer", DART, onActor(velocity(0, 16), "StuckOffsetX > -31 && StuckOffsetX <= -28")),
  // [MGOOOOOO] MAP05: struck as it comes out beside the player, stuck in the open.
  actor("ZXStickyDrillPlayer", STICKY_DRILL, onActor(velocity(0, 10), `StuckOffsetX >= -28 && StuckOffsetX <= -20 && x >= ${FAR}`)),
  // [MGOOOOOO] MAP06: up through the slab into the player's feet over it.
  actor("ZXDrillUp", `${DRILL}\n  BurrowDistance 64`, [spawn(1, velocity(0, 0, 8)), fly(), when("Death", "z >= 128 && z < 140")]),
  actor("ZXStickyDrillUp", `${STICKY_DRILL}\n  BurrowDistance 64`, [later(1, 40, velocity(0, 0, 8)), fly(), when("Stick.Actor", "z >= 128", "Hold"), HOLD, forbidden("Death")]),
  // [MGOOOOOO] MAP07: stuck on the east wall, then shot dead along an axis.
  actor("ZXMineShot", MINE, [spawn(2, velocity(0, 16)), fly(), when("Stick.Wall", "x > 1000", "Hold"), HOLD, reached("Death")]),
  actor("ZXMineWest", MINE, [spawn(2, velocity(180, 16)), fly(), when("Stick.Wall", `x < ${FAR + 16}`, "Hold"), HOLD, reached("Pain", "Hold"), forbidden("Death")]),
  actor("ZXDrillAtMine", DRILL, [later(1, 40, velocity(0, 10)), fly(), when("Death", `x >= ${FAR}`)]),
  // [MGOOOOOO] It explodes on its lane's sealed far wall and stays there, so what rides its nose keeps a host.
  actor("ZXCarrier", CARRIER, [spawn(1, velocity(0, 4)), fly("x > 640", "Through"), reached("Through", "Flown"), `  Flown:\n${STAY}`, "  Death:\n    BAL1 C -1\n    Stop"]),
  actor("ZXDartRider", `${DART}`, [spawn(1, velocity(0, 16)), fly(), `  Stick.Actor:\n    BAL1 A 1 A_JumpIf(x > 620 && StuckTo == 1, "Through")\n    Loop`, reached("Through"), forbidden("Stick.Wall")]),
  actor("ZXMineRider", MINE, [spawn(1, velocity(0, 16)), fly(), `  Stick.Actor:\n    BAL1 A 1 A_JumpIf(x > 620 && StuckTo == 1, "Through")\n    Loop`, reached("Through"), forbidden("Stick.Wall")]),
  // [MGOOOOOO] Stuck on the nose of the carrier coming at it, it rides through the wall ahead of it, the carrier never striking it.
  actor("ZXMineHeadOn", MINE, [spawn(1, velocity(180, 16)), fly(), `  Stick.Actor:\n    BAL1 A 1 A_JumpIf(x > 620 && StuckTo == 1, "Through")\n    Loop`, reached("Through"),
    forbidden("Stick.Wall"), forbidden("Death")]),
  actor("ZXDrillCrossEast", `${DRILL}\n  -NOBLOCKMAP\n  +SHOOTABLE\n  +NOBLOOD\n  Health 50`, [spawn(1, velocity(0, 10)), fly("x > 680", "Through"), reached("Through", "Flown"), `  Flown:\n${STAY}`]),
  actor("ZXDrillCrossWest", `${DRILL}\n  -NOBLOCKMAP\n  +SHOOTABLE\n  +NOBLOOD\n  Health 50`, [spawn(1, velocity(180, 10)), fly("x < 470", "Through"), reached("Through", "Flown"), `  Flown:\n${STAY}`]),
  // [MGOOOOOO] MAP08: radius 12, so fired from 12 short of a line or a dummy it spawns touching it.
  // [MGOOOOOO] On the shut door's face, it rides the door's bottom up as the door opens.
  actor("ZXDartBlankDoor", `${DART}\n  Radius 12`, [`  Spawn:\n    BAL1 A -1\n    Stop`, when("Stick.Wall", "StuckTo == 2", "Ride"), `  Ride:\n    BAL1 B 1 A_JumpIf(z > 200, "Rode")\n    Loop`,
    reached("Rode"), forbidden("Stick.Actor"), forbidden("Death")]),
  actor("ZXDartBlankActor", `${DART}\n  Radius 12`, [`  Spawn:\n    BAL1 A -1\n    Stop`, when("Stick.Actor", "StuckTo == 1", "Hold"), HOLD, forbidden("Stick.Wall"), forbidden("Death")]),
  actor("ZXStickyDrillBlank", `${STICKY_DRILL}\n  Radius 12\n  Speed 16\n  BurrowDistance 128`, [`  Spawn:\n    BAL1 A -1\n    Stop`, when("Stick.Wall", "x > 1000", "Hold"), HOLD,
    forbidden("Stick.Actor"), forbidden("Death")]),
  shooter("ZXShooterDoor", "ZXDartBlankDoor", 2),
  shooter("ZXShooterActor", "ZXDartBlankActor"),
  shooter("ZXShooterWall", "ZXStickyDrillBlank"),
  // [MGOOOOOO] MAP12: set off once the save is near, so each is mid-tunnel or crossing when the save is made.
  actor("ZXStickyDrillSteepLate", STICKY_DRILL, [later(1, 45, velocity(70, 10)), fly(), when("Stick.Actor", `x >= ${FAR}`, "Hold"), HOLD, forbidden("Death")]),
  actor("ZXDrillCrossEastLate", `${DRILL}\n  -NOBLOCKMAP\n  +SHOOTABLE\n  +NOBLOOD\n  Health 50`, [later(1, 52, velocity(0, 10)), fly("x > 680", "Through"),
    reached("Through", "Flown"), `  Flown:\n${STAY}`]),
  actor("ZXDrillCrossWestLate", `${DRILL}\n  -NOBLOCKMAP\n  +SHOOTABLE\n  +NOBLOOD\n  Health 50`, [later(1, 52, velocity(180, 10)), fly("x < 470", "Through"),
    reached("Through", "Flown"), `  Flown:\n${STAY}`]),
  // [MGOOOOOO] MAP12 and MAP14: stuck to an octagon that turns, it turns with it.
  actor("ZXDartTurns", `${DART}\n  +STICKFOLLOWANGLE`, onActor(velocity(0, 16))),
  // [MGOOOOOO] MAP13: stuck to a monster the script morphs and unmorphs.
  actor("ZXDartAtMorph", DART, onActor(velocity(0, 16))),
  dummy("ZXMorphTarget", "  Monster\n  fua_HitSides 8\n"),
  // [MGOOOOOO] MAP14: a mine riding a 16-gon round to its far side, shot dead there; a dart facing out of an octagon that faces on as the octagon turns.
  actor("ZXMineTurns", `${MINE}\n  +STICKFOLLOWANGLE`, [spawn(2, velocity(0, 16)), fly(), when("Stick.Actor", "StuckTo == 1", "Hold"), HOLD, reached("Death"),
    forbidden("Stick.Wall")]),
  actor("ZXDartFaces", `${DART}\n  +STICKFOLLOWANGLE\n  +STICKFACESURFACE`, [spawn(2, velocity(0, 16)), fly(), when("Stick.Actor", "angle > 179 && angle < 181", "Hold"),
    waits("Hold", "angle > 269 && angle < 271"), forbidden("Stick.Wall"), forbidden("Death")]),
  // [MGOOOOOO] MAP11: a sticky drill flying past the server's octagon, burrowing the east wall and sticking to the far room's north wall.
  actor("ZXNetStickyDrill", `${STICKY_DRILL}\n  Speed 20`, [go(velocity(45, 20)), fly(), HOLD.replace("Hold", "Stick")]),
  // [MGOOOOOO] MAP09: the player's sticky drill, counted in by the trigger that fires it.
  actor("ZXPlayerStickyDrill", STICKY_DRILL, ["  Spawn:\n    BAL1 A -1\n    Stop", when("Stick.Actor", `x >= ${FAR - 4}`, "Hold"), HOLD, forbidden("Death")]),
  // [MGOOOOOO] MAP15: a monster whose morph does not save it, leaving a corpse, and a dart kept on that corpse.
  dummy("ZXMorphTargetMortal", "  Monster\n  fua_HitSides 8\n", { mortal: true }),
  actor("ZXDartPastDeath", `${DART}\n  +STICKPASTDEATH`, onActor(velocity(0, 16))),
  // [MGOOOOOO] MAP16: against a horizon its spawn destroys it, so it explodes there and never sticks; counted in by the trigger that fires it.
  actor("ZXDartHorizon", `${DART}\n  Radius 12`, ["  Spawn:\n    BAL1 A -1\n    Stop", forbidden("Stick"), reached("Death")]),
  // [MGOOOOOO] MAP17: fired 60 degrees down from 8 up by a shooter of radius 16, whose spawn step puts it under the floor.
  shooter("ZXShooterDown", "ZXDartDown", 1, { radius: 16, height: 8, pitch: -60 }),
  actor("ZXDartDown", "  Projectile\n  Radius 4\n  Height 8\n  Speed 30\n  Damage (1)\n  +STICKY", ["  Spawn:\n    BAL1 A -1\n    Stop", when("Stick.Floor", "StuckTo == 3", "Hold"), HOLD,
    forbidden("Stick.Wall"), forbidden("Death")]),
  // [MGOOOOOO] MAP19: a solid rider stuck 30 ahead of the player and 24 up, 6 short of their box.
  actor("ZXSolidRider", "  Radius 8\n  Height 16\n  +SOLID\n  +NOGRAVITY", [spawn(1, "A_fua_Stick(AAPTR_PLAYER1, FUA_STICK_OFFSET, 30, 0, 24)"), fly("StuckTo == 1", "Stuck"),
    reached("Stuck")]),
  `
Actor ZXFireDartDoor : CustomInventory
{
  States
  {
  Pickup:
    TNT1 A 0 ${IN}
    TNT1 A 0 ${IN}
    TNT1 A 0 A_FireCustomMissile("ZXDartBlankDoor", 0, 0)
    Stop
  }
}

Actor ZXFireDartHorizon : CustomInventory
{
  States
  {
  Pickup:
    TNT1 A 0 ${IN}
    TNT1 A 0 A_FireCustomMissile("ZXDartHorizon", 0, 0)
    Stop
  }
}

// [MGOOOOOO] MAP18: a turret whose mine sticks on the player's front from 20 up, where autoaim would find it.
Actor ZXTurretMineLow
{
  Radius 8
  Height 32
  +NOGRAVITY
  States
  {
  Spawn:
    TNT1 A 5
    TNT1 A 0 A_CustomMissile("ZXMinePlayer", 20, 0, 0, CMF_AIMDIRECTION)
    TNT1 A -1
    Stop
  }
}
`,
  `
Actor ZXFireStickyDrill : CustomInventory
{
  States
  {
  Pickup:
    TNT1 A 0 ${IN}
    TNT1 A 0 A_FireCustomMissile("ZXPlayerStickyDrill", 0, 0)
    Stop
  }
}

Actor ZXFireBullet : CustomInventory
{
  States
  {
  Pickup:
    TNT1 A 0 A_FireBullets(0, 0, 1, 20, "BulletPuff", FBF_NORANDOM)
    Stop
  }
}

Actor ZXFireRocket : CustomInventory
{
  States
  {
  Pickup:
    TNT1 A 0 ${IN}
    TNT1 A 0 A_FireCustomMissile("ZXRocket", 0, 0)
    Stop
  }
}

// [MGOOOOOO] MAP10: the player's rocket flies past the mine on the player's front and goes off at the far wall.
Actor ZXRocket
{
  Projectile
  Radius 11
  Height 8
  Speed 20
  Damage (20)
  States
  {
  Spawn:
    MISL A -1
    Stop
${when("Death", "x < 300", "Boom")}
  Boom:
    MISL B 8 A_Explode(64, 128, 0)
    Stop
  }
}

// [MGOOOOOO] MAP10: a turret firing a shootable sticky mine east at the player.
Actor ZXTurretMine
{
  Radius 8
  Height 32
  +NOGRAVITY
  States
  {
  Spawn:
    TNT1 A 5
    TNT1 A 0 A_CustomMissile("ZXMinePlayer", 32, 0, 0, CMF_AIMDIRECTION)
    TNT1 A -1
    Stop
  }
}

// [MGOOOOOO] Stuck to the player, it takes MINE_TID for the script's health check, and the player's own shots never kill it.
Actor ZXMinePlayer
{
${MINE}
  States
  {
${spawn(1)}
${fly()}
  Stick.Actor:
    BAL1 A 0 Thing_ChangeTID(0, ${MINE_TID})
    BAL1 A 0 A_JumpIf(StuckTo == 1, "Stick.ActorOk")
${STAY}
${reached("Stick.ActorOk")}
${forbidden("Death")}
  }
}

// [MGOOOOOO] MAP13: what the script morphs the monster and the player into.
Actor ZXMorphedDummy : MorphedMonster
{
  Radius 10
  Height 24
  Health 1000
  Mass 100000
  +NOBLOOD
  +DONTTHRUST
  States
  {
  Spawn:
    TROO A -1
    Stop
  }
}

Actor ZXMorphedPlayer : DoomPlayer
{
  Player.MorphWeapon "Pistol"
}

Actor ZXSpot
{
  Radius 1
  Height 16
  +NOBLOCKMAP
  +NOSECTOR
  +NOGRAVITY
  States
  {
  Spawn:
    TNT1 A -1
    Stop
  }
}

Actor ZXPuff
{
  +NOINTERACTION
  States
  {
  Spawn:
    TNT1 A 1
    Stop
  }
}
`,
].join("");

export function behavior(map) {
  return countedBehavior({ counter: COUNTER_CVAR, failures: FAILURES_CVAR, spawn: MAPS[map].spawn, before: MAPS[map].before || [], after: MAPS[map].after || [],
    strings: MAPS[map].strings || [], spotTid: SPOT_TID, actorTid: ACTOR_TID });
}

export function buildHitComboPk3(maps = Object.keys(MAPS)) {
  return pk3([
    ...maps.map((map) => ({ name: `maps/${map}.wad`, data: wad(mapLumps(map, buildMap(map), { behavior: behavior(map) })) })),
    { name: "decorate.txt", data: DECORATE },
    { name: "mapinfo.txt", data: maps.map((map) => `map ${map} "${MAPS[map].title}"\n{\n}\n`).join("") },
    { name: "cvarinfo.txt", data: `server int ${COUNTER_CVAR} = 0;\nserver int ${FAILURES_CVAR} = 0;\n` },
  ]);
}

// [MGOOOOOO] Actors and checks that never did the right thing, each counted in at spawn (or as a check starts) and out once it did.
export const COUNTER = { command: COUNTER_CVAR, label: "projectiles, dummies and checks that did not burrow, stick, strike or ride right",
  pattern: `"${COUNTER_CVAR}" is "(-?\\d+)"`, ceiling: 0, floor: 0 };

// [MGOOOOOO] Past the slowest map: the carriers through MAP07's walls by tic 100, MAP06's second drill, check and 30-tic hold by 110, MAP15's checks by 110.
export const HOLD_TICS = 180;

// [MGOOOOOO] The maps the run judges; one played by hand is left out.
export const JUDGED = Object.keys(MAPS).filter((map) => !MAPS[map].manual);

export const SIDES = [{ name: "hitcombo", launchCvars: { ...MUTE, sv_nomonsters: 0 } }];

// [MGOOOOOO] The burrowers of a map's midRun that do not stand inside their walls now, by state.actors, as the save is about to be made.
async function notMidRun(c, map) {
  const { actors } = await c.rpc("state.actors", { limit: 100000 });
  return (MAPS[map].midRun || []).flatMap(([i, lo, hi]) => {
    const a = actors.find((x) => x.tid === T(i));
    return a && a.x > lo && a.x < hi ? [] : [`${MAPS[map].spawn[i][0]} at x ${a ? a.x : "(gone)"} when saved, not inside ${lo}-${hi}`];
  });
}

// [MGOOOOOO] Each map's console lines and script run with god mode off, which the launch's sandbox turned on and the player's body must take hits without, then judged by its counter HOLD_TICS after the puke went in, naming its script's failed checks.
export async function judgeLaunch(c, inst, label) {
  const map = label.split(" ")[0];
  const exec = (text) => cap.exec(c, text, { quietMs: 400 });
  const god = await ensureCheat(c, CHEATS.find((ch) => ch.command === "god"), cap, false);
  if (god.on !== false) return { line: `FAIL ${map}: god mode could not be turned off (${JSON.stringify(god)})`, failed: 1 };
  for (const line of MAPS[map].console || []) await exec(line);
  // [MGOOOOOO] Waits count on the map's own clock from where the puke went in, as the puke's wait for quiet lets the world run on and a load restores the clock.
  const start = Number((await c.rpc("sim.tic", {})).leveltime);
  await exec("puke 1");
  // [MGOOOOOO] A map saved mid-combination is loaded back a few tics after the save, its scripts and actors going on from there.
  const saveAt = MAPS[map].saveAt || 0;
  let late = [];
  if (saveAt) {
    await cap.waitLevelTime(c, start + saveAt);
    late = await notMidRun(c, map);
    await exec("save fuactl_hitcombo.zds");
    await cap.waitTics(c, 5);
    await exec("load fuactl_hitcombo.zds");
    await cap.waitInLevel(c, undefined, { pressThrough: true });
  }
  await cap.waitLevelTime(c, start + HOLD_TICS, { timeoutMs: holdWaitMs(HOLD_TICS) });
  const verdict = judgeCounter(map, await exec(COUNTER.command), COUNTER);
  const failures = Number(new RegExp(`"${FAILURES_CVAR}" is "(-?\\d+)"`).exec(await exec(FAILURES_CVAR))?.[1] ?? 0);
  const notes = [...(failures ? [`script checks failed: ${failedChecks(failures).join(", ")}`] : []), ...late];
  if (!notes.length) return verdict;
  return { line: `${late.length ? verdict.line.replace(/^PASS/, "FAIL") : verdict.line}; ${notes.join("; ")}`, failed: late.length ? 1 : verdict.failed };
}

runScenarioIfMain(import.meta.url, () => ({ name: "hitcombo", wad: buildHitComboPk3(), maps: JUDGED, sides: SIDES, judgeLaunch }), compareEachLaunch);
