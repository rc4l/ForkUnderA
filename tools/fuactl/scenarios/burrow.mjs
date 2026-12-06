// [MGOOOOOO] Burrowing missiles (features/burrow) through walls, floors and a 3D floor, refused, dead-ended and left where they died, passing corridors too narrow for them, timed, striking (in a gap too narrow for them too), on gravity arcs, bouncing (and bouncing first), counted, re-routed round a shut door, and probed, read and ended from ACS: exit 0 when each does what its flags, properties and scripts say.
//
// usage:  node scenarios/burrow.mjs [port]
import { UdmfMap, wad, mapLumps, pk3 } from "../src/udmf.mjs";
import { acsScripts, addToCVar, callFunc, callSpecial, AcsScript, ACSF, PCD } from "../src/acs.mjs";
import { SPECIAL, THING } from "../src/doomnums.mjs";
import { runScenarioIfMain, compareCounter, MUTE } from "../src/template.mjs";

export const COUNTER_CVAR = "zx_burrow_wrong";
const ROOM = { heightfloor: 0, heightceiling: 256, texturefloor: "FLOOR4_8", textureceiling: "CEIL3_5", lightlevel: 192 };
const WALL = { texturemiddle: "STARTAN2" };
const SPOT_TID = 10;
// [MGOOOOOO] The tid script 1 gives the map's n-th spawned actor.
const ACTOR_TID = 100;
// [MGOOOOOO] The west room's east wall, the face most drills burrow, and the x past which a drill came through a 64-thick wall.
export const FACE_X = 512;
const THROUGH_X = 600;
const LINE_ID = 5;
const SLAB_TAG = 6;
const DOOR_TAG = 7;

// [MGOOOOOO] Counts an actor in at spawn and out once it did right, through scripts 2 and 3; the counter must end at 0.
const IN = "ACS_ExecuteAlways(2, 0)";
const OUT = "ACS_ExecuteAlways(3, 0)";

// [MGOOOOOO] A plain gravity arc's height where it crosses x 705, fired from (500, 64) at 10 across and 4 up under gravity 0.25: straight through the 64 wall it keeps its impact velocity out of it at x 585.
function arcHeights() {
  const g = 0.25, vz = 4, z0 = 64, uOut = 8.5, m = 12;
  const straight = z0 + vz * uOut + vz * m - g * m * (m - 1) / 2;
  const u = uOut + m;
  const kept = z0 + vz * u - g * u * (u - 1) / 2;
  return { straight, kept };
}
export const ARC = arcHeights();

// [MGOOOOOO] The burrow functions' and properties' numbers, stricmp's, and comparisons as p-codes.
export const BURROW = { Probe: 24090, Texture: 24091, Abort: 24092, Distance: 57, Count: 60 };
const STRICMP = 64;
const ONE = 65536;
const OP = { "==": PCD.EQ, "<": PCD.LT, ">": 22 };
const handle = (tid) => callFunc(ACSF.fua_GetActorHandle, [tid]);
const setProperty = (tid, property, value) => [PCD.PUSHNUMBER, tid, PCD.PUSHNUMBER, property, PCD.PUSHNUMBER, value, PCD.SETACTORPROPERTY];
const getProperty = (tid, property) => [PCD.PUSHNUMBER, tid, PCD.PUSHNUMBER, property, PCD.GETACTORPROPERTY];

// [MGOOOOOO] Steps of a script run after the spawns: a { delay }, words to { run }, or a check counted in and out again when { words } op want holds, so the counter ends at 0 only if every check held.
function scriptChecks(steps) {
  return (at) => {
    const s = new AcsScript();
    steps.forEach((st, k) => {
      if (st.delay) s.emit(PCD.DELAYDIRECT, st.delay);
      else if (st.run) s.emit(...st.run);
      else s.emit(...addToCVar(0, 1), ...st.words, PCD.PUSHNUMBER, st.want, OP[st.op]).jump(PCD.IFNOTGOTO, `no${k}`).emit(...addToCVar(0, -1)).label(`no${k}`);
    });
    return s.words(at);
  };
}

// [MGOOOOOO] MAP14's script, its activator the player at the west end facing the 64 wall: four probes and an abort of nothing, the short drill's distance and count set and read, then 8 tics in the textures read and two drills ended.
function acsMapChecks(strings) {
  const me = handle(0);
  const texture = (tid, face) => callFunc(STRICMP, [callFunc(BURROW.Texture, [handle(tid), face]), strings.indexOf("STARTAN2")]);
  return scriptChecks([
    { words: callFunc(BURROW.Probe, [me, 512 * ONE]), op: ">", want: 63.5 * ONE },
    { words: callFunc(BURROW.Probe, [me, 512 * ONE]), op: "<", want: 64.5 * ONE },
    { words: callFunc(BURROW.Probe, [me, 128 * ONE, 0, ONE / 4]), op: "==", want: -ONE },
    { words: callFunc(BURROW.Probe, [me, 128 * ONE, 0, ONE / 4, 1]), op: "==", want: -2 * ONE },
    { words: callFunc(BURROW.Probe, [me, 32 * ONE, ONE / 2, 0]), op: "==", want: 0 },
    { words: callFunc(BURROW.Abort, [me]), op: "==", want: 0 },
    { run: setProperty(ACTOR_TID, BURROW.Distance, 32 * ONE) },
    { words: getProperty(ACTOR_TID, BURROW.Distance), op: "==", want: 32 * ONE },
    { words: callFunc(ACSF.CheckActorProperty, [ACTOR_TID, BURROW.Distance, 32 * ONE]), op: "==", want: 1 },
    { run: setProperty(ACTOR_TID, BURROW.Count, -3) },
    { words: getProperty(ACTOR_TID, BURROW.Count), op: "==", want: 0 },
    { delay: 8 },
    { words: texture(ACTOR_TID + 1, 0), op: "==", want: 0 },
    { words: texture(ACTOR_TID + 1, 1), op: "==", want: 0 },
    { words: callFunc(BURROW.Abort, [handle(ACTOR_TID + 2), 1]), op: "==", want: 1 },
    { words: callFunc(BURROW.Abort, [handle(ACTOR_TID + 3), 0]), op: "==", want: 1 },
  ]);
}

// [MGOOOOOO] Each map: its title, the actors puke 1 spawns at spots SPOT_TID.. (class, x, y, z), how the map is built, and ACS run before and after the spawns.
export const MAPS = {
  MAP01: { title: "Through a wall", spawn: [["ZXDrill", 496, 128, 64]], build: (m) => twoRooms(m, 64) },
  MAP02: { title: "Too thick", spawn: [["ZXDrillStopped", 496, 128, 64]], build: (m) => twoRooms(m, 192) },
  // [MGOOOOOO] A spot's height is over the floor beneath it, so 36 over the block's 64 starts the block drills at 100.
  MAP03: { title: "Floors and a block", spawn: [["ZXDrillWallsDown", 100, 128, 32], ["ZXDrillBlock", 310, 128, 36], ["ZXDrillFloorsOnly", 310, 192, 36]],
    build: blockMap },
  MAP04: { title: "3D floor", spawn: [["ZXDrillUp", 256, 96, 32], ["ZXDrillUpNo3D", 256, 160, 32]], build: slabMap },
  MAP05: { title: "Slow in, fast out", spawn: [["ZXDrillTimed", 496, 128, 64]], build: (m) => twoRooms(m, 64) },
  MAP06: { title: "Dead end", spawn: [["ZXDrillDeadEnd", 496, 128, 64]], build: (m) => twoRooms(m, 192) },
  MAP07: { title: "Burrow-proof wall", spawn: [["ZXDrillStopped", 496, 128, 64]], build: (m) => twoRooms(m, 64, { blockprojectiles: true }) },
  MAP08: { title: "Unsealed by a script", spawn: [["ZXDrill", 496, 128, 64]], build: (m) => twoRooms(m, 64, { blockprojectiles: true, id: LINE_ID }),
    before: callSpecial(SPECIAL.Line_SetBlocking, [LINE_ID, 0, 16]) },
  MAP09: { title: "Strikes coming out", spawn: [["ZXBurrowDummy", 600, 192, 0], ["ZXDrillStrike", 496, 192, 32], ["ZXBurrowDummy", 600, 64, 0], ["ZXDrillRipper", 496, 64, 32]],
    build: (m) => twoRooms(m, 64) },
  MAP10: { title: "Gravity arcs", spawn: [["ZXDrillArc", 500, 64, 64], ["ZXDrillArcKept", 500, 192, 64]], build: (m) => twoRooms(m, 64) },
  MAP11: { title: "Burrow, then bounce", spawn: [["ZXDrillBouncer", 496, 128, 64]], build: (m) => twoRooms(m, 64) },
  MAP12: { title: "BurrowCount 1", spawn: [["ZXDrillOnce", 496, 128, 64]], build: threeRooms },
  MAP13: { title: "Door shuts on the way out", spawn: [["ZXDrillDoor", 496, 128, 64]], build: doorMap,
    after: [PCD.DELAYDIRECT, 5, ...callSpecial(SPECIAL.Door_Close, [DOOR_TAG, 255, 0])] },
  MAP14: { title: "From ACS", spawn: [["ZXDrillShortened", 496, 32, 64], ["ZXDrillRead", 496, 96, 64], ["ZXDrillCalledOut", 496, 160, 64], ["ZXDrillEnded", 496, 224, 64]],
    build: (m) => twoRooms(m, 64), strings: ["STARTAN2"], after: acsMapChecks },
  // [MGOOOOOO] Dead ends in the floor, a missile's and a fast projectile's, and one in the wall under gravity: each stays where it died.
  MAP15: { title: "Stays where it died", spawn: [["ZXDrillBuried", 256, 96, 64], ["ZXDrillBuriedFast", 256, 160, 64], ["ZXDrillBuriedArc", 480, 224, 64]],
    build: (m) => twoRooms(m, 64) },
  // [MGOOOOOO] 64-long drills cross gaps too narrow for them: one strikes a monster in the first gap and explodes there, a ripper rips one in each and comes out.
  MAP16: { title: "Strikes in a gap", spawn: [["ZXDrillLongStrike", 440, 76, 32], ["ZXBurrowSlimDummy", 588, 76, 0], ["ZXDrillLongRipper", 440, 200, 32],
    ["ZXBurrowSlimDummy", 588, 200, 0], ["ZXBurrowSlimDummy", 620, 200, 0]], build: gapsMap },
  // [MGOOOOOO] Past a 64 wall, corridors narrower than the drill: one shut at its end is no way out, so that drill explodes at the face; one opening into a room is passed, and that drill comes out in the room.
  MAP17: { title: "No room in a corridor", spawn: [["ZXDrillStopped", 496, 64, 64], ["ZXDrillNarrow", 496, 192, 64]], build: corridorsMap },
  // [MGOOOOOO] +BOUNCEBEFOREBURROW in the middle room: one bounces off the east wall and burrows the west one on its last bounce; one that bounces off floors alone burrows the east wall.
  MAP18: { title: "Bounce before burrow", spawn: [["ZXDrillBounceFirst", 700, 64, 64], ["ZXDrillWallNotBounced", 700, 192, 64]], build: threeRooms },
  // [MGOOOOOO] Dropping onto the block MAP03's drill burrows into, a floor bouncer with +BOUNCEBEFOREBURROW bounces off its top instead.
  MAP19: { title: "Bounces off a floor first", spawn: [["ZXDrillBlockBounces", 310, 128, 36]], build: blockMap },
};

// [MGOOOOOO] A west room to FACE_X and an east room `gap` past it, with nothing between them, so the gap is solid wall; eastLine styles the west room's east wall.
function twoRooms(m, gap, eastLine = {}) {
  m.room(0, 0, FACE_X, 256, ROOM, (edge) => ({ side: WALL, line: edge === "east" ? eastLine : {} }));
  m.room(FACE_X + gap, 0, 1024, 256, ROOM, () => ({ side: WALL }));
}

// [MGOOOOOO] Two 64-thick walls with a room between them.
function threeRooms(m) {
  m.room(0, 0, FACE_X, 256, ROOM, () => ({ side: WALL }));
  m.room(576, 0, 800, 256, ROOM, () => ({ side: WALL }));
  m.room(864, 0, 1024, 256, ROOM, () => ({ side: WALL }));
}

// [MGOOOOOO] One room with a block standing 64 high from x 300 to 500.
function blockMap(m) {
  const room = m.room(0, 0, 1024, 256, ROOM, () => ({ side: WALL }));
  m.block(300, 32, 500, 224, { ...ROOM, heightfloor: 64 }, room, () => ({ texturebottom: "STEP1" }));
}

// [MGOOOOOO] One room with a solid 3D floor from 96 to 128 over x 192-320, y 64-192, its control sector sealed away east.
function slabMap(m) {
  const room = m.room(0, 0, FACE_X, 256, ROOM, () => ({ side: WALL }));
  m.block(192, 64, 320, 192, { ...ROOM, id: SLAB_TAG }, room);
  m.room(3000, 0, 3064, 64, { ...ROOM, heightfloor: 96, heightceiling: 128 }, (edge) => ({ side: { texturemiddle: "COMPBLUE" },
    line: edge === "west" ? { special: SPECIAL.Sector_Set3DFloor, arg0: SLAB_TAG, arg1: 1, arg2: 0, arg3: 255 } : {} }));
}

// [MGOOOOOO] A solid pillar standing in a room, walked against the room's turn so the room is on each line's front.
function pillar(m, room, x0, y0, x1, y1) {
  m.wall(x0, y0, x1, y0, room, WALL);
  m.wall(x1, y0, x1, y1, room, WALL);
  m.wall(x1, y1, x0, y1, room, WALL);
  m.wall(x0, y1, x0, y0, room, WALL);
}

// [MGOOOOOO] Walls 64, 8 and 64 thick from FACE_X with 24-wide gaps between them, 56 from the first to the last.
function gapsMap(m) {
  const room = m.room(0, 0, 1200, 320, ROOM, () => ({ side: WALL }));
  for (const [x0, x1] of [[FACE_X, 576], [600, 608], [632, 696]]) pillar(m, room, x0, 16, x1, 264);
}

// [MGOOOOOO] The west room, a 64 wall, then two corridors 8 wide: from y 60 one shut at x 1024, from y 188 one opening at x 640 into a room.
function corridorsMap(m) {
  m.room(0, 0, FACE_X, 256, ROOM, () => ({ side: WALL }));
  m.room(576, 60, 1024, 68, ROOM, () => ({ side: WALL }));
  const corridor = m.sector(ROOM), room = m.sector(ROOM);
  m.wall(576, 188, 576, 196, corridor, WALL);
  m.wall(576, 196, 640, 196, corridor, WALL);
  m.opening(640, 196, 640, 188, corridor, room);
  m.wall(640, 188, 576, 188, corridor, WALL);
  m.wall(640, 128, 640, 188, room, WALL);
  m.wall(640, 196, 640, 256, room, WALL);
  m.wall(640, 256, 1024, 256, room, WALL);
  m.wall(1024, 256, 1024, 128, room, WALL);
  m.wall(1024, 128, 640, 128, room, WALL);
}

// [MGOOOOOO] The west room, a 64 wall, then an open door sector from 576 to 640 and the room past it, the door shut by ACS while a drill is in the wall.
function doorMap(m) {
  m.room(0, 0, FACE_X, 256, ROOM, () => ({ side: WALL }));
  const door = m.sector({ ...ROOM, id: DOOR_TAG }), east = m.sector(ROOM);
  m.wall(576, 0, 576, 256, door, WALL);
  m.wall(576, 256, 640, 256, door, WALL);
  m.wall(640, 0, 576, 0, door, WALL);
  m.opening(640, 256, 640, 0, door, east, { texturetop: "BIGDOOR2" }, { texturetop: "BIGDOOR2" });
  m.wall(640, 256, 1024, 256, east, WALL);
  m.wall(1024, 256, 1024, 0, east, WALL);
  m.wall(1024, 0, 640, 0, east, WALL);
}

export const PLAYER = { x: 64, y: 128 };

export function buildMap(map) {
  const m = new UdmfMap();
  MAPS[map].build(m);
  MAPS[map].spawn.forEach(([, x, y, height], i) => m.thing({ x, y, height, angle: 0, type: THING.MapSpot, id: SPOT_TID + i }));
  m.thing({ ...PLAYER, angle: 0, type: 1 });
  return m;
}

// [MGOOOOOO] A drill: radius 8, height 8, no damage unless asked, and its states.
function drill(name, body, states) {
  return `
Actor ${name}
{
  Projectile
  Radius 8
  Height 8
  Damage 0
${body}
  States
  {
${states}
  }
}
`;
}

const EAST = "A_ChangeVelocity(10, 0, 0, CVF_REPLACE)";
const STAY = "    BAL1 A -1\n    Stop";
// [MGOOOOOO] Spawn counts the drill in once for each event it must reach, so none can stand in for another, and sends it off to Fly.
const spawn = (need, velocity = EAST) => `  Spawn:\n${Array.from({ length: need }, (_, i) => `    BAL1 A 0 ${i ? "" : "NoDelay "}${IN}`).join("\n")}\n    BAL1 A 0 ${velocity}\n    Goto Fly`;
// [MGOOOOOO] Fly checks cond each tic and goes to label once it holds; with no cond it just flies.
const fly = (cond, label) => (cond ? `  Fly:\n    BAL1 A 1 A_JumpIf(${cond}, "${label}")\n    Loop` : `  Fly:\n${STAY}`);
// [MGOOOOOO] A required event: counts the drill out once, then goes on to next, or stops it there.
const reached = (label, next = null) => `  ${label}:\n    BAL1 A 0 ${OUT}\n${next ? `    Goto ${next}` : "    BAL1 A -1 A_Stop\n    Stop"}`;
// [MGOOOOOO] A forbidden event: counts the drill in again, so the map cannot end at 0.
const forbidden = (label) => `  ${label}:\n    BAL1 A 0 ${IN}\n${STAY}`;
// [MGOOOOOO] A required event decided by cond on entering label, else nothing counted and it goes on to next (or stays).
const when = (label, cond, next = null) => `  ${label}:\n    BAL1 A 0 A_JumpIf(${cond}, "${label}Ok")\n${next ? `    Goto ${next}` : STAY}\n${reached(`${label}Ok`, next)}`;
const DEAD = `  Death:\n${STAY}`;
// [MGOOOOOO] Dead inside: tics later cond must still hold of where it died, and it must never explode again.
const buried = (tics, cond) => `  Burrow.DeadEnd:\n    BAL1 A ${tics}\n    BAL1 A 0 A_JumpIf(${cond}, "Stayed")\n${STAY}\n${reached("Stayed")}\n${forbidden("Death")}`;
const DOWN = "A_ChangeVelocity(0, 0, -8, CVF_REPLACE)";

export const DECORATE = [
  drill("ZXDrill", "  +CANBURROW\n  BurrowDistance 128", [spawn(3), fly(`x > ${THROUGH_X}`, "Through"), reached("Through"),
    reached("Burrow", "Dig"), `  Dig:\n${STAY}`, reached("Burrow.Exit", "Fly"), DEAD].join("\n")),
  drill("ZXDrillStopped", "  +CANBURROW\n  BurrowDistance 128", [spawn(1), fly(`x > ${THROUGH_X}`, "Wrong"), forbidden("Wrong"),
    forbidden("Burrow"), when("Death", `x < ${FACE_X}`)].join("\n")),
  drill("ZXDrillWallsDown", "  +CANBURROWWALLS", [spawn(1, "A_ChangeVelocity(0, 0, -8, CVF_REPLACE)"), fly(), forbidden("Burrow"), when("Death", "z < 4")].join("\n")),
  drill("ZXDrillBlock", "  +CANBURROWFLOORS\n  +CANBURROWWALLS", [spawn(3, "A_ChangeVelocity(8, 0, -2, CVF_REPLACE)"), fly("x > 508 && x < 532 && z < 60", "Out"),
    reached("Out"), reached("Burrow.Floor", "Dig"), `  Dig:\n${STAY}`, reached("Burrow.Exit.Wall", "Fly"), DEAD].join("\n")),
  drill("ZXDrillFloorsOnly", "  +CANBURROWFLOORS", [spawn(1, "A_ChangeVelocity(8, 0, -2, CVF_REPLACE)"), fly(), forbidden("Burrow"),
    when("Death", "z >= 60 && x > 300 && x < 500")].join("\n")),
  drill("ZXDrillUp", "  +CANBURROW", [spawn(3, "A_ChangeVelocity(0, 0, 8, CVF_REPLACE)"), fly("z > 130", "Out"), reached("Out"),
    reached("Burrow.Ceiling", "Dig"), `  Dig:\n${STAY}`, reached("Burrow.Exit.Floor", "Fly"), DEAD].join("\n")),
  drill("ZXDrillUpNo3D", "  +CANBURROW\n  -CANBURROW3DFLOORS", [spawn(1, "A_ChangeVelocity(0, 0, 8, CVF_REPLACE)"), fly(), forbidden("Burrow"),
    when("Death", "z < 96")].join("\n")),
  drill("ZXDrillTimed", "  +CANBURROW\n  BurrowDistance 128\n  BurrowEnterTime 20\n  BurrowExitTime 3\n  var int user_t;",
    [spawn(3), fly(`x > ${THROUGH_X}`, "Through"), reached("Through"), reached("Burrow", "Dig"),
      `  Dig:\n    BAL1 A 1 A_SetUserVar("user_t", user_t + 1)\n    Loop`, when("Burrow.Exit", "user_t >= 22 && user_t <= 27", "Fly"), DEAD].join("\n")),
  drill("ZXDrillDeadEnd", "  +CANBURROW\n  +BURROWDEADENDS\n  BurrowDistance 128", [spawn(1), fly(), when("Burrow.DeadEnd", `x > ${FACE_X}`),
    forbidden("Death")].join("\n")),
  drill("ZXDrillStrike", "  +CANBURROW\n  Damage 5", [spawn(1), fly(), when("Death", "x > 576 && x < 600")].join("\n")),
  drill("ZXDrillRipper", "  +CANBURROW\n  +RIPPER\n  Damage 5", [spawn(1), fly("x > 640", "Through"), reached("Through"), DEAD].join("\n")),
  drill("ZXDrillArc", "  +CANBURROW\n  -NOGRAVITY\n  Gravity 0.25", [spawn(2, "A_ChangeVelocity(10, 0, 4, CVF_REPLACE)"), fly("x >= 700", "Check"),
    when("Check", `z > ${(ARC.straight - 3).toFixed(2)} && z < ${(ARC.straight + 3).toFixed(2)}`), reached("Burrow.Exit", "Fly"), DEAD].join("\n")),
  drill("ZXDrillArcKept", "  +CANBURROW\n  +BURROWGRAVITY\n  -NOGRAVITY\n  Gravity 0.25", [spawn(2, "A_ChangeVelocity(10, 0, 4, CVF_REPLACE)"), fly("x >= 700", "Check"),
    when("Check", `z > ${(ARC.kept - 3).toFixed(2)} && z < ${(ARC.kept + 3).toFixed(2)}`), reached("Burrow.Exit", "Fly"), DEAD].join("\n")),
  drill("ZXDrillBouncer", "  +CANBURROW\n  +BOUNCEONWALLS\n  BounceFactor 1.0\n  WallBounceFactor 1.0\n  BurrowCount 1", [spawn(3),
    fly(`velx < 0 && x > ${THROUGH_X}`, "Back"), reached("Back"), reached("Burrow", "Fly"), reached("Burrow.Exit", "Fly"), DEAD].join("\n")),
  drill("ZXDrillOnce", "  +CANBURROW\n  BurrowCount 1", [spawn(3), fly(), reached("Burrow", "Dig"), `  Dig:\n${STAY}`, reached("Burrow.Exit", "Fly"),
    when("Death", "x > 576 && x < 800")].join("\n")),
  // [MGOOOOOO] MAP18: bounced off x 800, then its last bounce gives way to a burrow west through the 576 wall; burrowing first, its one burrow would take it east and never back.
  drill("ZXDrillBounceFirst", "  +CANBURROW\n  +BOUNCEONWALLS\n  +BOUNCEBEFOREBURROW\n  BounceFactor 1.0\n  WallBounceFactor 1.0\n  BounceCount 2\n  BurrowCount 1",
    [spawn(3), fly(`velx < 0 && x < ${FACE_X - 16}`, "Back"), reached("Back"), when("Burrow", "x < 600", "Fly"), reached("Burrow.Exit", "Fly"), DEAD].join("\n")),
  drill("ZXDrillWallNotBounced", "  +CANBURROW\n  +BOUNCEONFLOORS\n  +BOUNCEBEFOREBURROW", [spawn(3), fly("x > 880", "Through"), reached("Through"),
    reached("Burrow", "Fly"), reached("Burrow.Exit", "Fly"), DEAD].join("\n")),
  // [MGOOOOOO] MAP19: coming down on the block's top, it bounces up off it.
  drill("ZXDrillBlockBounces", "  +CANBURROW\n  +BOUNCEONFLOORS\n  +BOUNCEBEFOREBURROW\n  BounceFactor 1.0", [spawn(1, "A_ChangeVelocity(8, 0, -2, CVF_REPLACE)"),
    fly("velz > 0", "Up"), reached("Up"), forbidden("Burrow"), DEAD].join("\n")),
  // [MGOOOOOO] Shut out at 584, it comes out past the door instead, starting out beyond x 600.
  drill("ZXDrillDoor", "  +CANBURROW\n  BurrowDistance 160\n  BurrowEnterTime 30", [spawn(2), fly("x > 650", "Through"), reached("Through"),
    `  Burrow:\n${STAY}`, when("Burrow.Exit", "x > 600", "Fly"), DEAD].join("\n")),
  // [MGOOOOOO] MAP14: cut to BurrowDistance 32 by ACS, it stops at the 64 wall; read while it sinks in; called out early; ended inside.
  drill("ZXDrillShortened", "  +CANBURROW\n  BurrowDistance 128", [spawn(1), fly(`x > ${THROUGH_X}`, "Wrong"), forbidden("Wrong"),
    forbidden("Burrow"), when("Death", `x < ${FACE_X}`)].join("\n")),
  drill("ZXDrillRead", "  +CANBURROW\n  BurrowEnterTime 20", [spawn(3), fly(`x > ${THROUGH_X}`, "Through"), reached("Through"),
    reached("Burrow", "Dig"), `  Dig:\n${STAY}`, reached("Burrow.Exit", "Fly"), DEAD].join("\n")),
  drill("ZXDrillCalledOut", "  +CANBURROW\n  BurrowEnterTime 20\n  var int user_t;", [spawn(3), fly(`x > ${THROUGH_X}`, "Through"), reached("Through"),
    reached("Burrow", "Dig"), `  Dig:\n    BAL1 A 1 A_SetUserVar("user_t", user_t + 1)\n    Loop`, when("Burrow.Exit", "user_t <= 12", "Fly"), DEAD].join("\n")),
  drill("ZXDrillEnded", "  +CANBURROW\n  BurrowEnterTime 20", [spawn(2), fly(), reached("Burrow", "Dig"), `  Dig:\n${STAY}`,
    when("Burrow.DeadEnd", `x > ${FACE_X - 8}`), forbidden("Burrow.Exit"), forbidden("Death")].join("\n")),
  // [MGOOOOOO] MAP15: 32 under the floor, where the floor would lift them; 16 into the wall, where gravity would drop it.
  drill("ZXDrillBuried", "  +CANBURROW\n  +BURROWDEADENDS\n  BurrowDistance 32", [spawn(1, DOWN), fly(), buried(6, "z < -16")].join("\n")),
  // [MGOOOOOO] A FastProjectile runs no NoDelay action, so this one counts itself in on its first tic's frame.
  drill("ZXDrillBuriedFast : FastProjectile", "  +CANBURROW\n  +BURROWDEADENDS\n  BurrowDistance 32",
    [`  Spawn:\n    BAL1 A 0\n    BAL1 A 0 ${IN}\n    BAL1 A 0 ${DOWN}\n    Goto Fly`, fly(), buried(6, "z < -16")].join("\n")),
  drill("ZXDrillBuriedArc", "  +CANBURROW\n  +BURROWDEADENDS\n  -NOGRAVITY\n  Gravity 0.25\n  BurrowDistance 16", [spawn(1), fly(), buried(20, "z > 40")].join("\n")),
  // [MGOOOOOO] MAP17: through the wall and the corridor too narrow for it, out into the room past it and flying on.
  drill("ZXDrillNarrow", "  +CANBURROW\n  BurrowDistance 160", [spawn(3), fly("x > 700", "Through"), reached("Through"), reached("Burrow", "Dig"),
    `  Dig:\n${STAY}`, reached("Burrow.Exit", "Fly"), DEAD].join("\n")),
  // [MGOOOOOO] MAP16: 64 long, longer than the gaps they cross.
  drill("ZXDrillLongStrike", "  +CANBURROW\n  Radius 32\n  Damage 5\n  BurrowDistance 256", [spawn(1), fly(), when("Death", "x > 576 && x < 600")].join("\n")),
  drill("ZXDrillLongRipper", "  +CANBURROW\n  +RIPPER\n  Radius 32\n  Damage 5\n  BurrowDistance 256", [spawn(1), fly("x > 760", "Through"), reached("Through"),
    DEAD].join("\n")),
  `
Actor ZXBurrowDummy
{
  Monster
  Radius 16
  Height 56
  Health 1000
  PainChance 256
  var int user_hit;
  States
  {
  Spawn:
    TROO A 0 NoDelay ${IN}
    TROO A -1
    Stop
  Pain:
    TROO A 0 A_JumpIf(user_hit, "Hurt")
    TROO A 0 A_SetUserVar("user_hit", 1)
    TROO A 0 ${OUT}
  Hurt:
    TROO A -1
    Stop
  }
}

Actor ZXBurrowSlimDummy : ZXBurrowDummy
{
  Radius 8
}
`,
].join("");

// [MGOOOOOO] Script 1, puked once the level is up, runs the map's before code, spawns its actors facing east with tids from ACTOR_TID, then runs its after code (or the words after(strings) gives for where they start); scripts 2 and 3 add to and take from the counter.
export function behavior(map) {
  const { spawn, before = [], after = [], strings: extra = [] } = MAPS[map];
  const strings = [COUNTER_CVAR, ...spawn.map(([cls]) => cls), ...extra];
  const code = spawn.flatMap((_, i) => [...callFunc(ACSF.SpawnSpotForced, [1 + i, SPOT_TID + i, ACTOR_TID + i, 0]), PCD.DROP]);
  const head = [...before, ...code];
  const tail = typeof after === "function" ? after(strings)(head.length) : after;
  return acsScripts([
    { code: [...head, ...tail, PCD.TERMINATE], open: false, number: 1 },
    { code: [...addToCVar(0, 1), PCD.TERMINATE], open: false, number: 2 },
    { code: [...addToCVar(0, -1), PCD.TERMINATE], open: false, number: 3 },
  ], strings);
}

export function buildBurrowPk3(maps = Object.keys(MAPS)) {
  return pk3([
    ...maps.map((map) => ({ name: `maps/${map}.wad`, data: wad(mapLumps(map, buildMap(map), { behavior: behavior(map) })) })),
    { name: "decorate.txt", data: DECORATE },
    { name: "mapinfo.txt", data: maps.map((map) => `map ${map} "${MAPS[map].title}"\n{\n}\n`).join("") },
    { name: "cvarinfo.txt", data: `server int ${COUNTER_CVAR} = 0;\n` },
  ]);
}

export const VANTAGES = [{ name: "west", at: { ...PLAYER, z: 0, angle: 0, pitch: 0 } }];

// [MGOOOOOO] Actors that never did the right thing, each counted in at spawn (and in a Burrow state) and out once it did.
export const COUNTER = { command: COUNTER_CVAR, label: "burrowers that did not burrow, stop or come out right",
  pattern: `"${COUNTER_CVAR}" is "(-?\\d+)"`, ceiling: 0, floor: 0 };

// [MGOOOOOO] Six seconds, past the slowest case (the shut door's 30-tic dig and its way round).
export const HOLD_TICS = 210;

// [MGOOOOOO] Offline launches set sv_nomonsters 1, which would refuse MAP09's dummies to ACS.
export const SIDES = [{ name: "burrow", launchCvars: { ...MUTE, sv_nomonsters: 0 }, commands: ["puke 1"] }];

runScenarioIfMain(import.meta.url, () => ({ name: "burrow", wad: buildBurrowPk3(), maps: Object.keys(MAPS),
  vantages: VANTAGES, counter: COUNTER, sides: SIDES, holdTics: HOLD_TICS }), compareCounter);
