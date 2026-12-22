// [Doruk-Aksoy] UZDoom's UDMF thing, line and sector keys the loader dropped or misread (features/udmf-keys), in the zdoom, dsda and eternity namespaces: exit 0 when a health factor scales, gravity 0 floats, float user keys set float and int variables, nocount leaves the counts, friendlyseeblocks is read, fractional heights keep their fraction, frictionfactor ices a floor and a walking line refuses an airborne cross; MAP04, ours only, has a walking line take a +REVERSEGRAVITY player's cross on the ceiling it stands on.
//
// usage:  node scenarios/udmfkeys.mjs [port]
//         node scenarios/udmfkeys.mjs --uzdoom     UZDoom (FUACTL_UZDOOM), against the same checks
import { UdmfMap, wad, mapLumps, pk3, float } from "../src/udmf.mjs";
import { acsScripts, callFunc, checksScript, checksCounter, counterValue, judgeChecksCounter, ACSF, PCD } from "../src/acs.mjs";
import { SPECIAL, THING } from "../src/doomnums.mjs";
import { runScenarioIfMain, compareCounter, MUTE } from "../src/template.mjs";
import { runUzdoom } from "../src/uzdoom.mjs";
import { tempDir } from "../src/tempdir.mjs";
import fs from "node:fs";
import path from "node:path";
import { fileURLToPath } from "node:url";

export const COUNTER_CVAR = "zx_udmfkeys_wrong";
export const STRINGS = [COUNTER_CVAR, "NOGRAVITY", "user_count", "user_speed", "user_level", "REVERSEGRAVITY"];
const S = Object.fromEntries(STRINGS.map((s, i) => [s, i]));
const FRAC = 65536;
const HEALTH_BONUS = 2014;
const LEVELINFO_TOTAL_ITEMS = 5, LEVELINFO_TOTAL_MONSTERS = 7, APROP_HEALTH = 0, APROP_FRIENDLYSEEBLOCKS = 48;

// [Doruk-Aksoy] The things' TIDs and the sectors' tags the checks read.
export const TID = { half: 11, double: 12, absolute: 13, nocount: 14, friend: 15, floater: 21, user: 22, icy: 42, dry: 43, airborne: 52, grounded: 54,
  activator: 0 };
export const TAG = { fraction: 31, ice: 41, walkAir: 51, walkGround: 53, walkCeiling: 61 };
const PLAYER = { x: 64, y: 64 };
// [Doruk-Aksoy] Where the two sliders start, the one on ice and the one on plain floor, both pushed east at 8 units a tic.
const SLIDE_X = 140, SLIDE_SPEED = 8;

export const PROBE = 31001, FLOATER = 31002;
// [Doruk-Aksoy] An inert actor that crosses monster lines, with the user variables the keys set, and its floating copy.
export const DECORATE = `actor ZxUdmfProbe ${PROBE}
{
  Radius 8
  Height 16
  +ACTIVATEMCROSS
  var int user_count;
  var float user_speed;
  var int user_level;
  States
  {
  Spawn:
    TNT1 A -1
    Stop
  }
}
actor ZxUdmfFloater : ZxUdmfProbe ${FLOATER}
{
  +NOGRAVITY
}
`;

const getProp = (tid, prop) => [PCD.PUSHNUMBER, tid, PCD.PUSHNUMBER, prop, PCD.GETACTORPROPERTY];
const actorX = (tid) => [PCD.PUSHNUMBER, tid, PCD.GETACTORX];

// [Doruk-Aksoy] The words that leave each kind of fact on the stack.
export const READ = {
  health: (tid) => getProp(tid, APROP_HEALTH),
  seeBlocks: (tid) => getProp(tid, APROP_FRIENDLYSEEBLOCKS),
  z: (tid) => [PCD.PUSHNUMBER, tid, PCD.GETACTORZ],
  noGravity: (tid) => callFunc(ACSF.CheckFlag, [tid, S.NOGRAVITY]),
  userVar: ([tid, name]) => callFunc(ACSF.GetUserVariable, [tid, S[name]]),
  levelInfo: (what) => [PCD.PUSHNUMBER, what, PCD.GETLEVELINFO],
  floorZ: (tag) => [PCD.PUSHNUMBER, tag, PCD.PUSHNUMBER, 0, PCD.PUSHNUMBER, 0, PCD.GETSECTORFLOORZ],
  ceilingZ: (tag) => [PCD.PUSHNUMBER, tag, PCD.PUSHNUMBER, 0, PCD.PUSHNUMBER, 0, PCD.GETSECTORCEILINGZ],
  light: (tag) => [PCD.PUSHNUMBER, tag, PCD.GETSECTORLIGHTLEVEL],
  // [Doruk-Aksoy] 1 when the slider on ice went more than `units` further than the one on plain floor.
  iceLead: (units) => [...actorX(TID.icy), ...actorX(TID.dry), PCD.SUBTRACT, PCD.PUSHNUMBER, units * FRAC, PCD.GT],
};

// [Doruk-Aksoy] Each check, [what, kind, arg, want], each failing on a loader that misreads its key.
export const CHECKS = [
  ["health 0.5 halves a zombie's 20", "health", TID.half, 10],
  ["health 2.0 doubles it", "health", TID.double, 40],
  ["health -50.5 is 50", "health", TID.absolute, 50],
  ["gravity 0 sets NOGRAVITY", "noGravity", TID.floater, 1],
  ["gravity 0 keeps the thing at its height", "z", TID.floater, 64 * FRAC],
  ["user_count 7.9 is 7 in an int variable", "userVar", [TID.user, "user_count"], 7],
  ["user_speed 1.5 in a float variable", "userVar", [TID.user, "user_speed"], 1.5 * FRAC],
  ["user_level 3 in an int variable", "userVar", [TID.user, "user_level"], 3],
  ["nocount leaves the monster count at 3", "levelInfo", LEVELINFO_TOTAL_MONSTERS, 3],
  ["nocount leaves the item count at 1", "levelInfo", LEVELINFO_TOTAL_ITEMS, 1],
  ["friendlyseeblocks 20", "seeBlocks", TID.friend, 20],
  ["heightfloor 8.5", "floorZ", TAG.fraction, 8.5 * FRAC],
  ["heightceiling 120.25", "ceilingZ", TAG.fraction, 120.25 * FRAC],
  ["frictionfactor 0.97 lets a slider go 100 units further", "iceLead", 100, 1],
  ["a walking line refuses a floater's cross", "light", TAG.walkAir, 160],
  ["a walking line takes a cross on the ground", "light", TAG.walkGround, 200],
];

// [Doruk-Aksoy] Ours only, since UZDoom has no reverse gravity, and reverse gravity turns only players: the puking player reversed, then pushed over a walking line.
const CEILING = 256, PLAYER_HEIGHT = 56;
export const REVERSED_CHECKS = [
  ["the reversed player hangs from the ceiling", "z", TID.activator, (CEILING - PLAYER_HEIGHT) * FRAC],
  ["a walking line takes a reversed player's cross on the ceiling", "light", TAG.walkCeiling, 200],
];

// [Doruk-Aksoy] Every map is the same level in another namespace UZDoom reads as zdoom's.
export const MAPS = { MAP01: "zdoom", MAP02: "dsda", MAP03: "eternity" };
export const REVERSED_MAP = "MAP04";
export const checksFor = (map) => (map === REVERSED_MAP ? REVERSED_CHECKS : CHECKS);

const WALL = { side: { texturemiddle: "STARTAN2" } };
const STEP = () => ({ texturebottom: "STARTAN2", texturetop: "STARTAN2" });

// [Doruk-Aksoy] Two rooms whose west lines are walking lines that change their light when crossed, one at y 500 and one at y 200.
function walkRooms(m, room, northTag, southTag) {
  const walkLine = (tag) => (edge) => (edge === "west" ? { special: SPECIAL.Light_ChangeToValue, arg0: tag, arg1: 200, monstercross: true,
    walking: true } : {});
  for (const [tag, y] of [[northTag, 450], [southTag, 150]]) {
    m.block(500, y, 600, y + 100, { heightfloor: 0, heightceiling: 256, texturefloor: "FLOOR4_8", textureceiling: "CEIL3_5", lightlevel: 160,
      id: tag }, room, undefined, undefined, walkLine(tag));
  }
}

const plainRoom = (m) => m.room(0, 0, 1024, 1024, { heightfloor: 0, heightceiling: CEILING, texturefloor: "FLOOR4_8", textureceiling: "CEIL3_5",
  lightlevel: 160 }, () => WALL);

// [Doruk-Aksoy] MAP04: a room whose west line, 36 units east of the player's start, is a walking line.
export function buildReversedMap() {
  const m = new UdmfMap({ namespace: "zdoom" });
  const walkLine = (edge) => (edge === "west" ? { special: SPECIAL.Light_ChangeToValue, arg0: TAG.walkCeiling, arg1: 200, playercross: true,
    walking: true } : {});
  m.block(PLAYER.x + 36, PLAYER.y - 50, PLAYER.x + 136, PLAYER.y + 50, { heightfloor: 0, heightceiling: CEILING, texturefloor: "FLOOR4_8",
    textureceiling: "CEIL3_5", lightlevel: 160, id: TAG.walkCeiling }, plainRoom(m), undefined, undefined, walkLine);
  m.thing({ ...PLAYER, angle: 0, type: 1 });
  return m;
}

export function buildMap(namespace) {
  const m = new UdmfMap({ namespace });
  const room = plainRoom(m);
  m.block(300, 600, 400, 700, { heightfloor: float(8.5), heightceiling: float(120.25), texturefloor: "FLAT14", textureceiling: "CEIL3_5",
    lightlevel: 160, id: TAG.fraction }, room, STEP);
  m.block(100, 300, 700, 400, { heightfloor: 0, heightceiling: 256, texturefloor: "FLAT19", textureceiling: "CEIL3_5", lightlevel: 160,
    id: TAG.ice, frictionfactor: 0.97 }, room);
  walkRooms(m, room, TAG.walkAir, TAG.walkGround);

  m.thing({ ...PLAYER, angle: 0, type: 1 });
  const zombie = (id, x, y, keys) => m.thing({ x, y, angle: 180, type: THING.Zombieman, id, dormant: true, ...keys });
  zombie(TID.half, 900, 900, { health: float(0.5) });
  zombie(TID.double, 900, 800, { health: float(2) });
  zombie(TID.absolute, 900, 700, { health: float(-50.5) });
  zombie(TID.nocount, 800, 900, { nocount: true });
  zombie(TID.friend, 800, 800, { friend: true, friendlyseeblocks: 20 });
  m.thing({ x: 700, y: 900, angle: 0, type: HEALTH_BONUS, nocount: true });
  m.thing({ x: 700, y: 800, angle: 0, type: HEALTH_BONUS });
  m.thing({ x: 600, y: 900, angle: 0, type: PROBE, id: TID.floater, height: float(64), gravity: float(0) });
  m.thing({ x: 600, y: 800, angle: 0, type: PROBE, id: TID.user, user_count: 7.9, user_speed: 1.5, user_level: 3 });
  m.thing({ x: SLIDE_X, y: 350, angle: 0, type: PROBE, id: TID.icy });
  m.thing({ x: SLIDE_X, y: 200, angle: 0, type: PROBE, id: TID.dry });
  m.thing({ x: 460, y: 500, angle: 0, type: FLOATER, id: TID.airborne, height: float(32) });
  m.thing({ x: 460, y: 200, angle: 0, type: PROBE, id: TID.grounded });
  return m;
}

// [Doruk-Aksoy] The OPEN script: the two sliders and the two line crossers pushed east as the level starts.
export function pushScript() {
  const push = (tid, speed) => [...callFunc(ACSF.SetActorVelocity, [tid, speed * FRAC, 0, 0, 0, 0]), PCD.DROP];
  return [...push(TID.icy, SLIDE_SPEED), ...push(TID.dry, SLIDE_SPEED), ...push(TID.airborne, 4), ...push(TID.grounded, SLIDE_SPEED),
    PCD.TERMINATE];
}

// [Doruk-Aksoy] MAP04's puke, before its checks: the player reversed, and pushed east once it has fallen up to the ceiling, after the vantage's setpos too.
export const REVERSED_SETTLE_TICS = 50;
export function reversedPrelude() {
  return [...callFunc(ACSF.SetActorFlag, [TID.activator, S.REVERSEGRAVITY, 1]), PCD.DROP, PCD.DELAYDIRECT, REVERSED_SETTLE_TICS,
    ...callFunc(ACSF.SetActorVelocity, [TID.activator, 8 * FRAC, 0, 0, 0, 0]), PCD.DROP];
}

// [Doruk-Aksoy] The checks read 70 tics after the puke, once the plain-floor slider has stopped and the one on ice has long passed it.
export const DELAY_TICS = 70;

const behaviorOf = (checks, push, prelude = [], delayTics = DELAY_TICS) => acsScripts([{ code: (at) => [...prelude,
  ...checksScript(checks, READ, { delayTics, at: at + prelude.length })], open: false, number: 1 }, { code: push, open: true, number: 2 }], STRINGS);

// [Doruk-Aksoy] The three namespace maps, and with `reversed` (ours) MAP04, read at the same 70 tics after the puke.
export function buildUdmfKeysPk3({ reversed = false } = {}) {
  const behavior = behaviorOf(CHECKS, pushScript());
  const maps = Object.entries(MAPS).map(([map, namespace]) => ({ map, title: namespace, data: wad(mapLumps(map, buildMap(namespace), { behavior })) }));
  if (reversed) {
    maps.push({ map: REVERSED_MAP, title: "reverse gravity",
      data: wad(mapLumps(REVERSED_MAP, buildReversedMap(), { behavior: behaviorOf(REVERSED_CHECKS, [PCD.TERMINATE], reversedPrelude(),
        DELAY_TICS - REVERSED_SETTLE_TICS) })) });
  }
  return pk3([
    ...maps.map(({ map, data }) => ({ name: `maps/${map}.wad`, data })),
    { name: "mapinfo.txt", data: maps.map(({ map, title }) => `map ${map} "UDMF keys ${title}"\n{\n}\n`).join("") },
    { name: "cvarinfo.txt", data: `server int ${COUNTER_CVAR} = 0;\n` },
    { name: "decorate.txt", data: DECORATE },
  ]);
}

export const COUNTER = checksCounter(COUNTER_CVAR, checksFor);

// [Doruk-Aksoy] UZDoom's side: each map puked and its counter printed once the checks have read.
export const uzdoomChain = () => `wait 35;puke 1;wait ${DELAY_TICS + 35};${COUNTER_CVAR};quit`;

if (process.argv.includes("--uzdoom") && process.argv[1] && path.resolve(process.argv[1]) === fileURLToPath(import.meta.url)) {
  const dir = tempDir("udmfkeys-uzdoom-");
  const pk3File = path.join(dir, "udmfkeys.pk3");
  fs.writeFileSync(pk3File, buildUdmfKeysPk3());
  let failed = 0;
  for (const map of Object.keys(MAPS)) {
    const faults = judgeChecksCounter(CHECKS, counterValue(runUzdoom({ pk3: pk3File, map, chain: uzdoomChain(), dir: path.join(dir, map) }), COUNTER_CVAR));
    console.log(faults.length ? `FAIL UZDoom ${map}: ${faults.join("; ")}` : `PASS UZDoom ${map}: ${CHECKS.length} checks`);
    failed += faults.length ? 1 : 0;
  }
  process.exit(failed ? 1 : 0);
} else {
  runScenarioIfMain(import.meta.url, () => ({ name: "udmfkeys", wad: buildUdmfKeysPk3({ reversed: true }), maps: [...Object.keys(MAPS), REVERSED_MAP],
    vantages: [{ name: "start", at: { ...PLAYER, z: 0, angle: 0, pitch: 0 } }], counter: COUNTER, holdTics: DELAY_TICS + 35,
    sides: [{ name: "keys", launchCvars: { ...MUTE, sv_nomonsters: 0 }, commands: ["puke 1"] }] }), compareCounter);
}
