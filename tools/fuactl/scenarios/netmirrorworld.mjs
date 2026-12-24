// [Kaori-Chani] Phase 6's fail-first: exit 0 when a client's scripts find the server's barrels by
// the net ids it hands out, count and trace them, its shots agree, and health reads as served.
//
// usage:  node scenarios/netmirrorworld.mjs
import fs from "node:fs";
import os from "node:os";
import path from "node:path";
import { UdmfMap, wad, mapLumps, pk3 } from "../src/udmf.mjs";
import { acsScripts, callFunc, callSpecial, ACSF, PCD, SCRIPT, SCRIPTF } from "../src/acs.mjs";
import { SPECIAL, THING } from "../src/doomnums.mjs";
import { runScenarioIfMain, compareNetplay } from "../src/template.mjs";
import { addClient, readEngineLog, SNAP_SERVER_CVARS } from "../src/netplay.mjs";
import { withNetCopies, addPlayerStarts, runSteps, who, result, actorRows }
  from "../src/netacs.mjs";
import { parseConsoleJson } from "../src/telemetry.mjs";
import { matchShots } from "./farhitscan.mjs";
import { isRef } from "./acshandles.mjs";
import { JUMPLOG, jumpLines } from "./nettracersmoke.mjs";
import * as cap from "../src/capture.mjs";

const ROOM = { heightfloor: 0, heightceiling: 256, texturefloor: "FLOOR4_8",
  textureceiling: "CEIL3_5", lightlevel: 192 };
export const STRINGS = ["mwa", "mwb", "mwc", "mwd", "mwe1", "mwe2", " ", "ExplosiveBarrel",
  "MwSoundPistol", "MwLanePost", "MwPlainPistol", "mwf", "MwVictim", "mwg", "MwSparker",
  "MwSpark", "MwShot", "MwExSpark", "mwh", "mwi", "mwis", "RevenantTracer", "RevenantTracerSmoke",
  "mwfs", "MwLauncher", "MwSeeker", "MwTrail", "mwj", "MwBall", "MwBallTrail", "MwBallLoop",
  "MwBlock", "mwl", "mwm", "args", "mwn", "mwnr", "mwns", "MwHidePost", "mwes"];
const S = Object.fromEntries(STRINGS.map((s, i) => [s, i]));
// [Kaori-Chani] fua_ handles, queries and traces (acshandles, acsqueries, acstraces).
const FN = { GetActorHandle: 24020, HandleValid: 24021, QueryCreate: 24040, QueryClear: 24042,
  QueryFilter: 24043, FindActors: 24045, FindActorsOfClass: 24046, TracerCreate: 24050,
  LineTrace: 24055, GetField: 24030, Trace: 24056 };
// [Kaori-Chani] PCD_SETTHINGSPECIAL, which acs.mjs does not name.
const SETTHINGSPECIAL = 180;
const SET_ACTIVATOR = 12, FQ_CLASS = 1, FQ_DEAD = 4, TRF_ABSPOSITION = 1, HIT_ACTOR = 4;
const APROP_HEALTH = 0, ACTOR_MONSTER = 0x10, ACTOR_DEAD = 0x40;
const fx = (n) => Math.round(n * 65536);
const fn = (name, ...args) => callFunc(FN[name], args);
const num = (n) => [PCD.PUSHNUMBER, n];
const sv = (n) => [PCD.PUSHSCRIPTVAR, n];
const setSv = (n, words) => [...words, PCD.ASSIGNSCRIPTVAR, n];
const kept = [PCD.PUSHGLOBALVAR, 1];
// [Kaori-Chani] Part N's handle, which the removing client takes before its script removes it.
const keptN = [PCD.PUSHGLOBALVAR, 2];
const netOf = (tid) => callFunc(ACSF.GetNetID, [tid, 0]);
const activator = (tid) => [...callFunc(SET_ACTIVATOR, [tid]), PCD.DROP];
const isBarrel = callFunc(ACSF.CheckActorClass, [0, S.ExplosiveBarrel]);
const executeAlways = (script, a1, a2, a3 = num(0)) => [...num(script), ...num(0), ...a1, ...a2,
  ...a3, PCD.LSPEC1 + 4, SPECIAL.ACS_ExecuteAlways];
const value = (v) => [PCD.PUSHNUMBER, S[" "], PCD.PRINTSTRING, ...v, PCD.PRINTNUMBER];
const logWords = (tag, values) => [PCD.BEGINPRINT, PCD.PUSHNUMBER, S[tag], PCD.PRINTSTRING,
  ...values.flatMap(value), PCD.ENDLOG];
const logScript = (tag, values, before = []) => [...before, ...logWords(tag, values),
  PCD.TERMINATE];

// [Kaori-Chani] Tids only the server's scripts read: A, C and D's barrels, E's, and B's spawn.
export const TID = { a: 11, b: 12, c: 13, removed: 14, spawned: 20, lane: 21, victim: 30,
  hurt: 32, tracer: 33, launcher: 34, seeker: 35, launcherA: 40, launcherB: 41, ballA: 42,
  ballB: 43, blockA: 44, blockB: 45, tagged: 46, retagged: 47, argsPost: 48, hidden: 49,
  launcherC: 50, ballC: 51, blockC: 52, launcherD: 53, ballD: 54, blockD: 55 };
// [Kaori-Chani] Each inside part C's area; barrel a and part E's, read after the lane's fire, 30
// degrees or more off each lane zombieman's line to the shooter.
export const BARRELS = [[1000, 1000, TID.a], [1420, 700, TID.b], [1100, 900, TID.c],
  [1300, 860, TID.removed]];
// [Kaori-Chani] Barrel b, on part D's lane, at 25 degrees or more, as 30 is outside part C's area.
export const B_OFF = 25;
// [Kaori-Chani] How far a barrel's blast reaches another on the larger axis, 128 and its radius.
export const BLAST_REACH = 138;
export const ZOMBIES = [1628, 1700, 1772], STANDER_ED = 20690;
export const SHOOTER_X = 128, SHOOTER_Y = 512, SHOTS = 8;
// [Kaori-Chani] Part D's lane post, 592 units from the shooter, outside the collide band: a
// barrel that can't die, so a burst of shots never leaves the sound pistol nothing to hit.
export const LANE_BARREL = [720, SHOOTER_Y];
// [Kaori-Chani] Part D's zombieman, which has no state to walk in and no shot moves, so the
// client's trace and the server's a ping later meet it in one place; it dies and bleeds as stock's.
const STANDER_DECORATE = `actor MwStander ${STANDER_ED}\n{\n  Health 20\n  Radius 20\n  Height 56\n`
  + "  Monster\n  +DONTTHRUST\n  States\n  {\n  Spawn:\n    POSS A -1\n    Stop\n"
  + "  Death:\n    POSS H 5\n    POSS I 5 A_NoBlocking\n    POSS L -1\n    Stop\n  }\n}\n";
// [Kaori-Chani] One accurate shot a press, however long a busy client holds the button, and no
// alert: a plain puff, and one with a hit sound.
// [Kaori-Chani] Part G: a lasting client-side thing, and a monster whose 8-tic idle loop, one
// mirror advance however rarely a client draws, spawns three: two new spawners and the control.
const lasting = (name, extra) => `actor ${name}\n{\n  +CLIENTSIDEONLY\n  +NOINTERACTION\n${extra}`
  + "  States\n  {\n  Spawn:\n    TNT1 A 3000\n    Stop\n  }\n}\n";
// [Kaori-Chani] Part G's sparker is never shot or targeted, as a stray bullet
// would wake it into the fight, where it stops spawning and its own shots can kill barrel a.
const SPARKER_DECORATE = "actor MwSparker : Zombieman\n{\n  -SHOOTABLE\n  +NEVERTARGET\n"
  + "  States\n  {\n  Spawn:\n"
  + "    POSS A 2 A_SpawnObject(\"MwSpark\")\n"
  + "    POSS A 2 A_SpawnProjectile(\"MwShot\", 32, 0, 0, 2)\n"
  + "    POSS B 2 A_SpawnItemEx(\"MwExSpark\", 0, 0, 0, 0, 0, 0, 0, 128)\n"
  + "    POSS B 2 A_SpawnProjectile(\"MwShot\", 32, 0, 0, 0, 0, 8)\n    Loop\n  }\n}\n";
// [Kaori-Chani] Part J: a launcher that only stands, and a slow missile whose trail action aims at
// its target, the launcher, as a Revenant tracer's would at its shooter.
const SEEKER_DECORATE = "actor MwLauncher\n{\n  Radius 8\n  Height 16\n  +NOGRAVITY\n"
  + "  States\n  {\n  Spawn:\n    TNT1 A -1\n    Stop\n  }\n}\n"
  + "actor MwSeeker\n{\n  Radius 6\n  Height 8\n  Speed 2\n  Damage 0\n  +MISSILE\n"
  + "  +NOGRAVITY\n  +DONTSPLASH\n  +SEEKERMISSILE\n  States\n  {\n  Spawn:\n"
  + "    BAL1 A 2 A_CustomMissile(\"MwTrail\", 0, 0, 0, 0)\n    Loop\n"
  + "  Death:\n    BAL1 C 6\n    Stop\n  }\n}\n";
// [Kaori-Chani] Part K: a ball trailing every tic from two frames, its ring leaving seed in flight,
// standing in Death for its stop to be read, and the solid block near the players it hits.
const BALL_DECORATE = "actor MwBall\n{\n  Radius 6\n  Height 8\n  Speed 4\n  Damage 0\n"
  + "  +MISSILE\n  +NOGRAVITY\n  +DONTSPLASH\n  States\n  {\n  Spawn:\n"
  + "    BAL1 A 1 A_CustomMissile(\"MwBallTrail\", 0, 0, 0, 0)\n"
  + "    BAL1 B 1 A_CustomMissile(\"MwBallTrail\", 0, 0, 0, 0)\n    Loop\n"
  + "  Death:\n    BAL1 C 700\n    Stop\n  }\n}\n"
  // [Kaori-Chani] Ball C flies one looping state, so no record takes its ring out of its first seed.
  + "actor MwBallLoop : MwBall\n{\n  States\n  {\n  Spawn:\n"
  + "    BAL1 A 1 A_CustomMissile(\"MwBallTrail\", 0, 0, 0, 0)\n    Loop\n  }\n}\n"
  + "actor MwBlock\n{\n  Radius 16\n  Height 64\n  +SOLID\n  States\n  {\n  Spawn:\n"
  + "    BAR1 A -1\n    Stop\n  }\n}\n";
const pistol = (name, puff) => `actor ${name} : Pistol\n{\n  +WEAPON.NOAUTOFIRE\n`
  + "  +WEAPON.NOALERT\n  States\n"
  + `  {\n  Fire:\n    PISG A 4\n    PISG B 6 A_FireBullets(0, 0, 1, 5, "${puff}")\n`
  + "    PISG C 4\n    PISG B 5\n    Goto Ready\n  }\n}\n";
export const DECORATE = "actor MwSoundPuff : BulletPuff\n{\n  SeeSound \"weapons/pistol\"\n}\n"
  + "actor MwLanePost : ExplosiveBarrel\n{\n  Health 1000000\n}\n"
  + "actor MwHidePost : ExplosiveBarrel\n{\n  Health 1000000\n}\n"
  + "actor MwVictim : Zombieman\n{\n}\n" + STANDER_DECORATE
  + lasting("MwSpark", "") + lasting("MwShot", "  +MISSILE\n  Speed 0\n")
  + lasting("MwExSpark", "") + SPARKER_DECORATE + SEEKER_DECORATE
  + lasting("MwTrail", "  +MISSILE\n  Speed 0\n") + BALL_DECORATE
  // [Kaori-Chani] +NOCLIP, or a trail spawned within its radius of the block fails its spawn move.
  + lasting("MwBallTrail", "  +MISSILE\n  +NOCLIP\n  Speed 0\n")
  + pistol("MwPlainPistol", "BulletPuff") + pistol("MwSoundPistol", "MwSoundPuff");
export const AREA = [1000, 600, 0, 450];
export const LANE = { x: 600, y: 700, z: 16 };
// [Kaori-Chani] Ten seconds, since the shooter's client, busy with its shots, can print late.
const MORE = 350;
// [Kaori-Chani] Server scripts are puked on its console; C and D get copies at +1000 for START.
export const N = { A: 1, C: 3, D: 4, E_KEEP: 5, E_REMOVE: 6, E_READ: 7, B: 8, LANE: 9,
  LANE_REMOVE: 10, GIVE: 11, F: 12, F_READ: 13, G: 14, G_READ: 15, H: 16, I: 17, I_READ: 18,
  I_SERVER: 19, I_REMOVE: 20, J: 21, K: 22, L: 23, L_READ: 24, M: 25, M_READ: 26, N: 27,
  N_SHAKE: 28, N_READ: 29, N_REPLACE: 30,
  CL_A: 101, CL_E_KEEP: 105, CL_E_READ: 107, CL_B: 108, CL_F: 112, CL_G: 114, CL_H: 116,
  CL_I: 120, CL_J: 121, CL_L: 123, CL_M: 124, CL_N_REMOVE: 125, CL_N: 126 };
// [Kaori-Chani] Part F's victim, inside part C's area and out of the lane, and what the server
// does: barrel a hurt to 10, the victim overkilled past what two bytes of health hold.
export const VICTIM = [1200, 450], VICTIM_HEALTH = 20, OVERKILL = 100000, A_HEALTH = 10,
  BARREL_HEALTH = 20;
// [Kaori-Chani] Part G's spawner, near every start and out of the lane, as a mirror spawns only
// within its work tiers.
export const SPARKER = [300, 300];
// [Kaori-Chani] Part H's room, out of every client's view: south-west of every start, past the
// cone's near radius and inside the cull distance, so only the out-of-view hold applies.
export const HURT_ROOM = [-1700, -1700, -1300, -1300], HURT_DAMAGE = 5, HURT_AFTER = 15;
export const ZOMBIE_HEALTH = 20;
// [Kaori-Chani] Part I's tracers, clear of what earlier parts leave, which a still missile explodes
// on, and the tics each machine counts the smoke a client makes itself (ComputeCosClientMakes).
export const TRACER_SPOT = [700, 150, 32], SMOKE_TICS = 140;
// [Kaori-Chani] A backstop wide of the 0.41 to 1.50 times a ring seeded a tic off strays smoke to,
// not what catches a double, which can read under it (1.82 on the runner): judgeIEvents does.
export const SMOKE_MAX = 2.5;
// [Kaori-Chani] RevenantTracerSmoke's life, PUFF ABABC 4, so the server's sum over the window holds
// at least sum / SMOKE_LIFE spawns, each with A_Tracer's puff.
export const SMOKE_LIFE = 20;
// [Kaori-Chani] Part J's launcher, the seeker's speed east, the tics it flies before the server
// removes the launcher, and the tics each client then counts its trail.
export const J_SPOT = [300, 700], J_SPEED = 2, J_LEAD = 35, J_TICS = 140;
// [Kaori-Chani] Part K's launchers, the blocks the balls fly west into, near enough the players
// that a client animates the balls itself, their speed, the tics to A's launcher going and to
// each stop being read, how near two trails stand to be a stack, the most a lane may stack, how
// far off a lane a trail is still its ball's, and the stall that makes a frame owe about five and
// a half tics (156 ms).
export const K_A = [1400, 225], K_B = [1400, 380], K_BLOCK_X = 400, K_SPEED = 4, K_LEAD = 20,
  K_READ = 350, K_STACK = 0.5, K_STACK_MAX = 3, K_LANE = 32, K_STALL_US = 150000;
// [Kaori-Chani] Ball C's launcher, kept as B's is, south of A's lane and of part I's tracers.
export const K_C = [1400, 70];
// [Kaori-Chani] Ball D's launcher, 42 from its block, so it flies 4 tics and hits on the 5th: about
// one stalled frame, so the frame making its mirror sees it fly and the next sees its Death.
export const K_D = [442, 600];
// [Kaori-Chani] Part L's post, near the starts and clear of every other part, and the tics it
// stands under its first TID before the server changes it.
export const L_SPOT = [500, 900], L_LEAD = 35;
// [Kaori-Chani] Part M's post, the tics between its spawn and each args change, the first args
// and the second, args 0, 2 and 4 of which each client reads.
export const M_SPOT = [700, 900], M_LEAD = 35, M_FIRST = [11, 0, 0, 0, 0],
  M_ARGS = [22, 0, 33, 0, -44], M_READ = [0, 2, 4];
// [Kaori-Chani] Part N's post, the tics before one client removes it, the server's shake, a step
// each way, and its length, the trace through the post's spot, and the wait for its replacement.
export const N_SPOT = [900, 900], N_LEAD = 35, N_SHIFT = 16, N_STEP = 5, N_TICS = 70,
  N_TRACE = 200, N_HEALTH = 1000000, N_REPLACED = 175;

// [Kaori-Chani] Part A: each barrel the activator of a CLIENTSIDE script given its net id.
const serverA = () => [...[TID.a, TID.b, TID.c].flatMap((tid, i) => [...activator(tid),
  ...executeAlways(N.CL_A, netOf(tid), num(i))]), PCD.TERMINATE];
// [Kaori-Chani] Index, net id, the activator's class and net id, then by net id class and handle.
const clientA = () => logScript("mwa", [sv(1), sv(0), isBarrel, callFunc(ACSF.GetNetID, [0, 0]),
  callFunc(ACSF.SetActivatorByNetID, [sv(0)]), isBarrel,
  fn("HandleValid", fn("GetActorHandle", 0))]);
// [Kaori-Chani] Part C: ThingCountName, CheckProximity from the player, a class and an area query.
const areaQuery = () => [...fn("QueryClear", sv(0)), PCD.DROP,
  ...fn("QueryFilter", sv(0), FQ_CLASS, S.ExplosiveBarrel), PCD.DROP,
  ...fn("FindActors", sv(0), ...AREA.map(fx))];
const clientC = () => logScript("mwc", [
  [PCD.PUSHNUMBER, S.ExplosiveBarrel, PCD.PUSHNUMBER, 0, PCD.THINGCOUNTNAME],
  callFunc(ACSF.CheckProximity, [0, S.ExplosiveBarrel, fx(2000), BARRELS.length]),
  fn("FindActorsOfClass", sv(0), S.ExplosiveBarrel), areaQuery()], setSv(0, fn("QueryCreate")));
// [Kaori-Chani] Part D: fua_LineTrace east from a map point, along a lane with one barrel in it.
const clientD = () => logScript("mwd", [fn("LineTrace", sv(0), 0, 0, fx(2048), 0,
  TRF_ABSPOSITION, fx(LANE.z), fx(LANE.x), fx(LANE.y))], setSv(0, fn("TracerCreate")));
// [Kaori-Chani] Part D's lane barrel, spawned and removed by the server, and the sound pistol,
// given by a NET script the shooter pukes.
const serverLane = () => [...callFunc(ACSF.SpawnForced, [S.MwLanePost,
  ...LANE_BARREL.map(fx), 0, TID.lane, 0]), PCD.DROP, PCD.TERMINATE];
const serverLaneRemove = () => [...num(TID.lane), PCD.LSPEC1, SPECIAL.Thing_Remove, PCD.TERMINATE];
const giveLanePistols = () => [...num(S.MwPlainPistol), ...num(1), PCD.GIVEINVENTORY,
  ...num(S.MwSoundPistol), ...num(1), PCD.GIVEINVENTORY, PCD.TERMINATE];
// [Kaori-Chani] Part E: a handle kept to the barrel the server then removes, read again after,
// and the server's line, whether that barrel is there and whole as the clients look.
const serverEKeep = () => [...logWords("mwes", [[...num(0), ...num(TID.removed), PCD.THINGCOUNT],
  [...num(TID.removed), ...num(APROP_HEALTH), PCD.GETACTORPROPERTY]]), ...activator(TID.removed),
  ...executeAlways(N.CL_E_KEEP, netOf(TID.removed), num(0)), PCD.TERMINATE];
const clientEKeep = () => logScript("mwe1", [kept, fn("HandleValid", kept)],
  [...callFunc(ACSF.SetActivatorByNetID, [sv(0)]), PCD.DROP, ...fn("GetActorHandle", 0),
    PCD.ASSIGNGLOBALVAR, 1]);
const serverERemove = () => [...num(TID.removed), PCD.LSPEC1, SPECIAL.Thing_Remove,
  PCD.TERMINATE];
const serverERead = () => [...executeAlways(N.CL_E_READ, num(0), num(0)), PCD.TERMINATE];
const clientERead = () => logScript("mwe2", [fn("HandleValid", kept)]);
// [Kaori-Chani] Part B: a barrel spawned and made a CLIENTSIDE script's activator in one tic.
export const B_SPOT = [700, 300];
const spawnB = () => [...callFunc(ACSF.SpawnForced, [S.ExplosiveBarrel, ...B_SPOT.map(fx), 0,
  TID.spawned, 0]), PCD.DROP];
const serverB = () => [...spawnB(), ...activator(TID.spawned),
  ...executeAlways(N.CL_B, netOf(TID.spawned), num(0)), PCD.TERMINATE];
const clientB = () => logScript("mwb", [sv(0), isBarrel, callFunc(ACSF.GetNetID, [0, 0])]);
// [Kaori-Chani] Part F's server line: barrel a's presence and health before the server wounds it,
// so anything that hurt it earlier in the run fails part F by name.
const serverFBefore = () => logWords("mwfs", [[...num(0), ...num(TID.a), PCD.THINGCOUNT],
  [...num(TID.a), ...num(APROP_HEALTH), PCD.GETACTORPROPERTY]]);
// [Kaori-Chani] Part F: health by net id, as GetActorProperty, ClassifyActor and an FQ_DEAD query
// read it, a wounded barrel's and a dead monster's, with no TID read on the client.
const serverF = () => [...serverFBefore(), ...callFunc(ACSF.SpawnForced, [S.MwVictim,
  ...VICTIM.map(fx), 0, TID.victim, 0]), PCD.DROP,
  ...callSpecial(SPECIAL.Thing_Damage, [TID.a, BARREL_HEALTH - A_HEALTH, 0]),
  ...callSpecial(SPECIAL.Thing_Damage, [TID.victim, OVERKILL, 0]), PCD.TERMINATE];
const serverFRead = () => [...executeAlways(N.CL_F, netOf(TID.a), netOf(TID.victim)),
  PCD.TERMINATE];
const health = [...num(0), ...num(APROP_HEALTH), PCD.GETACTORPROPERTY];
const deadQuery = () => [...fn("QueryClear", sv(2)), PCD.DROP,
  ...fn("QueryFilter", sv(2), FQ_CLASS, S.MwVictim), PCD.DROP,
  ...fn("QueryFilter", sv(2), FQ_DEAD, 0), PCD.DROP, ...fn("FindActors", sv(2), ...AREA.map(fx))];
const clientF = () => logScript("mwf", [callFunc(ACSF.SetActivatorByNetID, [sv(0)]), health,
  callFunc(ACSF.SetActivatorByNetID, [sv(1)]), health, [...num(0), PCD.CLASSIFYACTOR],
  deadQuery()], setSv(2, fn("QueryCreate")));
// [Kaori-Chani] Part G: the spawner placed by the server, and each client's count of what its
// mirror's spawner states made, which only the client can make.
// [Kaori-Chani] Part H: the server hurts the monster out of view and, HURT_AFTER tics on, has each
// client read its health by net id.
const serverH = () => [...callSpecial(SPECIAL.Thing_Damage, [TID.hurt, HURT_DAMAGE, 0]),
  PCD.DELAYDIRECT, HURT_AFTER, ...executeAlways(N.CL_H, netOf(TID.hurt), num(0)), PCD.TERMINATE];
const clientH = () => logScript("mwh", [callFunc(ACSF.SetActivatorByNetID, [sv(0)]), health]);
// [Kaori-Chani] Part I: the smoke a Revenant's tracer leaves, summed over SMOKE_TICS tics on each
// client and on the server, whose own sum shows the tracer smoked; unrolled, as jumps need offsets.
const smokeSum = (tag, after = []) => logScript(tag, [sv(0), ...after],
  Array.from({ length: SMOKE_TICS }, () => [
  PCD.PUSHSCRIPTVAR, 0, PCD.PUSHNUMBER, S.RevenantTracerSmoke, PCD.PUSHNUMBER, 0,
  PCD.THINGCOUNTNAME, PCD.ADD, PCD.ASSIGNSCRIPTVAR, 0, PCD.DELAYDIRECT, 1]).flat());
const tracer = () => [...callFunc(ACSF.SpawnForced, [S.RevenantTracer, ...TRACER_SPOT.map(fx),
  TID.tracer, 0]), PCD.DROP];
// [Kaori-Chani] The server's sum, with the tracers still there at its end, so a lost one fails I.
const serverISum = () => smokeSum("mwis", [[PCD.PUSHNUMBER, S.RevenantTracer, ...num(TID.tracer),
  PCD.THINGCOUNTNAME]]);
// [Kaori-Chani] The first on an odd tic, as A_Tracer runs from the next tic every second and smokes
// only on a fourth, and the second a tic on, for a client whose tics run at the other parity.
const serverI = () => [PCD.TIMER, ...num(1), PCD.ADD, ...num(2), PCD.MODULUS, PCD.DELAY,
  ...tracer(), PCD.DELAYDIRECT, 1, ...tracer(), PCD.TERMINATE];
const serverIRead = () => [...executeAlways(N.CL_I, num(0), num(0)),
  ...executeAlways(N.I_SERVER, num(0), num(0)), PCD.TERMINATE];
const serverIRemove = () => [...callSpecial(SPECIAL.Thing_Remove, [TID.tracer]), PCD.TERMINATE];
const serverG = () => [...callFunc(ACSF.SpawnForced, [S.MwSparker, ...SPARKER.map(fx), 0, 0, 0]),
  PCD.DROP, PCD.TERMINATE];
const serverGRead = () => [...executeAlways(N.CL_G, num(0), num(0)), PCD.TERMINATE];
const counted = (name) => [PCD.PUSHNUMBER, S[name], PCD.PUSHNUMBER, 0, PCD.THINGCOUNTNAME];
const clientG = () => logScript("mwg", ["MwSpark", "MwShot", "MwExSpark"].map(counted));
// [Kaori-Chani] Part J: the launcher placed and fired from by ACS SpawnProjectile, which makes it
// the seeker's target, then removed J_LEAD tics on, and the seeker removed once clients counted.
const SPAWN_PROJECTILE = 280;
const serverJ = () => [...callFunc(ACSF.SpawnForced, [S.MwLauncher, ...J_SPOT.map(fx), 0,
  TID.launcher, 0]), PCD.DROP, ...[TID.launcher, S.MwSeeker, 0, J_SPEED * 8, 0, 0, TID.seeker]
  .flatMap(num), SPAWN_PROJECTILE, PCD.DELAYDIRECT, J_LEAD,
  ...callSpecial(SPECIAL.Thing_Remove, [TID.launcher]), ...executeAlways(N.CL_J, num(0), num(0)),
  PCD.DELAYDIRECT, J_TICS + 35, ...callSpecial(SPECIAL.Thing_Remove, [TID.seeker]), PCD.TERMINATE];
// [Kaori-Chani] Part K: four balls fired west into their blocks, A's launcher removed in flight so
// A hits with no target, the rest removed once each client has read its lanes.
const WEST = 128;
const fireBall = (launcher, block, spot, ball, cls = S.MwBall) => [...callFunc(ACSF.SpawnForced,
  [S.MwBlock, fx(K_BLOCK_X), fx(spot[1]), 0, block, 0]), PCD.DROP, ...callFunc(ACSF.SpawnForced,
  [S.MwLauncher, ...spot.map(fx), 0, launcher, 0]), PCD.DROP,
  ...[launcher, cls, WEST, K_SPEED * 8, 0, 0, ball].flatMap(num), SPAWN_PROJECTILE];
const serverK = () => [...fireBall(TID.launcherA, TID.blockA, K_A, TID.ballA),
  ...fireBall(TID.launcherB, TID.blockB, K_B, TID.ballB),
  ...fireBall(TID.launcherC, TID.blockC, K_C, TID.ballC, S.MwBallLoop),
  ...fireBall(TID.launcherD, TID.blockD, K_D, TID.ballD), PCD.DELAYDIRECT, K_LEAD,
  ...callSpecial(SPECIAL.Thing_Remove, [TID.launcherA]), PCD.DELAYDIRECT, K_READ - K_LEAD + 70,
  ...[TID.launcherB, TID.launcherC, TID.launcherD, TID.blockA, TID.blockB, TID.blockC, TID.blockD]
  .flatMap((tid) => callSpecial(SPECIAL.Thing_Remove, [tid])), PCD.TERMINATE];
// [Kaori-Chani] Part L: a post spawned under one TID and moved to another by Thing_ChangeTID, a
// TID changed after spawn, which no other netplay scenario does; its read counts by each TID.
const serverL = () => [...callFunc(ACSF.SpawnForced, [S.MwLanePost, ...L_SPOT.map(fx), 0,
  TID.tagged, 0]), PCD.DROP, PCD.DELAYDIRECT, L_LEAD,
  ...callSpecial(SPECIAL.Thing_ChangeTID, [TID.tagged, TID.retagged]), PCD.TERMINATE];
const serverLRead = () => [...executeAlways(N.CL_L, num(0), num(0)), PCD.TERMINATE];
const countByTid = (tid) => [...num(0), ...num(tid), PCD.THINGCOUNT];
const clientL = () => logScript("mwl", [countByTid(TID.retagged), countByTid(TID.tagged)]);
// [Kaori-Chani] Part M: a post spawned with its class's args, then SetThingSpecial twice, the
// second after the first was told, which only SetThingArguments' mark sends on.
const setSpecial = (tid, args) => [...num(tid), ...num(0), ...args.flatMap(num), SETTHINGSPECIAL];
const serverM = () => [...callFunc(ACSF.SpawnForced, [S.MwLanePost, ...M_SPOT.map(fx), 0,
  TID.argsPost, 0]), PCD.DROP, PCD.DELAYDIRECT, M_LEAD, ...setSpecial(TID.argsPost, M_FIRST),
  PCD.DELAYDIRECT, M_LEAD, ...setSpecial(TID.argsPost, M_ARGS), PCD.TERMINATE];
const serverMRead = () => [...executeAlways(N.CL_M, num(0), num(0)), PCD.TERMINATE];
const clientM = () => logScript("mwm", M_READ.map((i) => fn("GetField", sv(0), S.args, i)),
  setSv(0, fn("GetActorHandle", TID.argsPost)));
// [Kaori-Chani] Part N: a post one client's script removes, a handle to it kept first, which the
// server then moves and hurts for N_TICS tics before every client looks for it by each route.
const spawnN = () => [...callFunc(ACSF.SpawnForced, [S.MwHidePost, ...N_SPOT.map(fx), 0,
  TID.hidden, 0]), PCD.DROP];
const serverN = () => [...spawnN(), PCD.TERMINATE];
const clientNRemove = () => logScript("mwnr", [keptN, countByTid(TID.hidden)],
  [...fn("GetActorHandle", TID.hidden), PCD.ASSIGNGLOBALVAR, 2,
    ...callSpecial(SPECIAL.Thing_Remove, [TID.hidden])]);
const moveN = (dx) => [...[TID.hidden, fx(N_SPOT[0] + dx), fx(N_SPOT[1]), 0, 0].flatMap(num),
  PCD.SETACTORPOSITION, PCD.DROP, ...callSpecial(SPECIAL.Thing_Damage, [TID.hidden, 1, 0]),
  PCD.DELAYDIRECT, N_STEP];
const serverNShake = () => [...Array.from({ length: N_TICS / (2 * N_STEP) },
  () => [...moveN(N_SHIFT), ...moveN(0)]).flat(), ...logWords("mwns", [countByTid(TID.hidden),
  [...num(TID.hidden), ...num(APROP_HEALTH), PCD.GETACTORPROPERTY]]),
  ...executeAlways(N.CL_N, num(0), num(0)), PCD.TERMINATE];
const serverNRead = () => [...executeAlways(N.CL_N, num(0), num(0)), PCD.TERMINATE];
const serverNReplace = () => [...callSpecial(SPECIAL.Thing_Remove, [TID.hidden]), ...spawnN(),
  PCD.TERMINATE];
const clientN = () => logScript("mwn", [countByTid(TID.hidden),
  [PCD.PUSHNUMBER, S.MwHidePost, ...num(TID.hidden), PCD.THINGCOUNTNAME],
  fn("HandleValid", fn("GetActorHandle", TID.hidden)), fn("FindActorsOfClass", sv(0), S.MwHidePost),
  fn("Trace", sv(1), fx(N_SPOT[0] - N_TRACE / 2), fx(N_SPOT[1]), fx(16), fx(1), 0, 0,
    fx(N_TRACE), 0), fn("HandleValid", keptN)],
  [...setSv(0, fn("QueryCreate")), ...setSv(1, fn("TracerCreate"))]);
// [Kaori-Chani] The trail a client holds as the launcher goes, and J_TICS tics on.
const clientJ = () => logScript("mwj", [sv(0), counted("MwTrail")],
  [...setSv(0, counted("MwTrail")), PCD.DELAYDIRECT, J_TICS]);

export function buildNetMirrorWorldPk3() {
  const m = new UdmfMap();
  m.room(0, 0, 2048, 1024, ROOM, () => ({ side: { texturemiddle: "STARTAN2" } }));
  m.thing({ x: SHOOTER_X, y: SHOOTER_Y, angle: 0, type: 1 });
  addPlayerStarts(m, [[128, 160], [128, 864], [64, 960]]);
  for (const [x, y, id] of BARRELS) m.thing({ x, y, angle: 0, type: THING.ExplosiveBarrel, id });
  for (const x of ZOMBIES)
    m.thing({ x, y: SHOOTER_Y, angle: 0, type: STANDER_ED });
  m.room(...HURT_ROOM, ROOM, () => ({ side: { texturemiddle: "STARTAN2" } }));
  m.thing({ x: (HURT_ROOM[0] + HURT_ROOM[2]) / 2, y: (HURT_ROOM[1] + HURT_ROOM[3]) / 2, angle: 0,
    type: THING.Zombieman, ambush: true, id: TID.hurt });
  const closed = (number, code, extra = {}) => ({ number, code, type: SCRIPT.CLOSED, ...extra });
  const clientside = (number, code) => closed(number, code, { flags: SCRIPTF.CLIENTSIDE, args: 2 });
  const scripts = withNetCopies([closed(N.A, serverA()), closed(N.C, clientC()),
    closed(N.D, clientD()), closed(N.E_KEEP, serverEKeep()), closed(N.E_REMOVE, serverERemove()),
    closed(N.E_READ, serverERead()), closed(N.B, serverB()), clientside(N.CL_A, clientA()),
    clientside(N.CL_E_KEEP, clientEKeep()), clientside(N.CL_E_READ, clientERead()),
    clientside(N.CL_B, clientB()), closed(N.LANE, serverLane()),
    closed(N.LANE_REMOVE, serverLaneRemove()), closed(N.F, serverF()),
    closed(N.F_READ, serverFRead()), clientside(N.CL_F, clientF()), closed(N.G, serverG()),
    closed(N.G_READ, serverGRead()), clientside(N.CL_G, clientG()), closed(N.H, serverH()),
    clientside(N.CL_H, clientH()), closed(N.I, serverI()), closed(N.I_READ, serverIRead()),
    closed(N.I_SERVER, serverISum()), closed(N.I_REMOVE, serverIRemove()),
    clientside(N.CL_I, smokeSum("mwi")), closed(N.J, serverJ()), clientside(N.CL_J, clientJ()),
    closed(N.K, serverK()), closed(N.L, serverL()), closed(N.L_READ, serverLRead()),
    clientside(N.CL_L, clientL()), closed(N.M, serverM()),
    closed(N.M_READ, serverMRead()), clientside(N.CL_M, clientM()), closed(N.N, serverN()),
    closed(N.N_SHAKE, serverNShake()), closed(N.N_READ, serverNRead()),
    closed(N.N_REPLACE, serverNReplace()), clientside(N.CL_N, clientN()),
    // [Kaori-Chani] NET too, so the one client that pukes it runs it, on that client alone.
    { ...clientside(N.CL_N_REMOVE, clientNRemove()), flags: SCRIPTF.CLIENTSIDE | SCRIPTF.NET },
    { number: N.GIVE, code: giveLanePistols(), type: SCRIPT.ENTER }], [N.C, N.D]);
  const behavior = acsScripts(scripts, STRINGS);
  return pk3([{ name: "maps/MAP01.wad", data: wad(mapLumps("MAP01", m, { behavior })) },
    { name: "decorate.txt", data: DECORATE }]);
}

// [Kaori-Chani] Every "<tag> n n ..." line in a machine's output, as arrays of numbers.
export function rowsOf(text, tag) {
  const line = new RegExp(`^\\s*${tag}((?: -?\\d+)+)\\s*$`, "gm");
  return [...String(text).matchAll(line)].map((x) => x[1].trim().split(" ").map(Number));
}

// [Kaori-Chani] Part A's faults: each barrel its script's activator, then found by its net id.
export function judgeA(rows) {
  const faults = [];
  for (let i = 0; i < 3; i++) {
    const r = rows.find((x) => x[0] === i);
    if (!r) { faults.push(`A: barrel ${i} logged nothing`); continue; }
    const [, net, cls, gn, byId, cls2, hv] = r;
    if (cls !== 1 || gn !== net)
      faults.push(`A: barrel ${i}'s activator read class ${cls}, net id ${gn}`);
    if (byId !== 1 || cls2 !== 1 || hv !== 1)
      faults.push(`A: SetActivatorByNetID(${net}) gave ${byId}, class ${cls2}, handle ${hv}`);
  }
  return faults;
}

export function judgeC(rows, barrels) {
  const r = rows[0];
  if (!r) return ["C: logged nothing"];
  const [count, prox, ofClass, area] = r;
  if (count === barrels && prox === 1 && ofClass === barrels && area === barrels) return [];
  return [`C: ThingCountName ${count}, CheckProximity ${prox}, class query ${ofClass},`
    + ` area query ${area}, not ${barrels} 1 ${barrels} ${barrels}`];
}

export function judgeD(rows) {
  const hit = rows[0]?.[0];
  if (hit === HIT_ACTOR) return [];
  return [`D: the lane's trace hit type ${hit ?? "nothing"}, not an actor`];
}

export function judgeE(keep, read) {
  const k = keep[0], r = read[0];
  if (!k) return ["E: logged no handle"];
  if (!r) return ["E: logged nothing after the removal"];
  const faults = [];
  if (!(isRef(k[0]) && k[1] === 1)) faults.push(`E: the handle by net id was ${k[0]}, valid ${k[1]}`);
  if (r[0] !== 0) faults.push(`E: after the server removed the barrel its handle read ${r[0]}`);
  return faults;
}

// [Kaori-Chani] Part E's server faults: its barrel present and whole when the clients look.
export function judgeEServer(rows) {
  const r = rows[0];
  if (!r) return ["E: the server logged nothing as the clients looked"];
  const [present, hp] = r;
  if (present !== 1) return ["E: the barrel was gone on the server as the clients looked"];
  if (hp !== BARREL_HEALTH)
    return [`E: the barrel's health was ${hp} on the server as the clients looked, not 20`];
  return [];
}

export function judgeB(rows) {
  const r = rows[0];
  if (!r) return ["B: logged nothing"];
  if (r[1] === 1 && r[2] === r[0]) return [];
  return [`B: the fresh barrel's activator read class ${r[1]}, net id ${r[2]}, not 1 and ${r[0]}`];
}

// [Kaori-Chani] Part F's faults: barrel a at its wounded health, the victim at the server's
// overkill and dead to ClassifyActor and to an FQ_DEAD query, each found by its net id.
export function judgeF(rows) {
  const r = rows[0];
  if (!r) return ["F: logged nothing"];
  const [byA, aHealth, byV, vHealth, vClass, dead] = r;
  const faults = [];
  if (byA !== 1 || byV !== 1) faults.push(`F: SetActivatorByNetID gave ${byA} and ${byV}`);
  if (aHealth !== A_HEALTH) faults.push(`F: barrel a's health read ${aHealth}, not ${A_HEALTH}`);
  const want = VICTIM_HEALTH - OVERKILL;
  if (vHealth !== want) faults.push(`F: the victim's health read ${vHealth}, not ${want}`);
  if ((vClass & (ACTOR_MONSTER | ACTOR_DEAD)) !== (ACTOR_MONSTER | ACTOR_DEAD))
    faults.push(`F: ClassifyActor read the victim as ${vClass}, not a dead monster`);
  if (dead !== 1) faults.push(`F: the query for a dead victim found ${dead}, not 1`);
  return faults;
}

// [Kaori-Chani] Part F's server faults: barrel a present and unhurt before the server wounds it.
export function judgeFServer(rows) {
  const r = rows[0];
  if (!r) return ["F: logged nothing before barrel a's wound"];
  const [present, hp] = r;
  if (present !== 1) return ["F: barrel a was gone before the server wounded it"];
  if (hp !== BARREL_HEALTH)
    return [`F: barrel a's health was ${hp} before the server wounded it, not ${BARREL_HEALTH}`];
  return [];
}

// [Kaori-Chani] Part J's faults: no trail on this client after the seeker's launcher went, as its
// mirror's trail action then had nothing to aim at.
export function judgeJ(rows) {
  const r = rows[0];
  if (!r) return ["J: logged nothing"];
  const [before, after] = r;
  if (after > before) return [];
  return [`J: no MwTrail on this client in the ${J_TICS} tics after the seeker's launcher went`
    + ` (${before} before, ${after} after)`];
}

// [Kaori-Chani] Part L's faults: the retagged post found once by its new TID and not by its old.
export function judgeL(rows) {
  const r = rows[0];
  if (!r) return ["L: logged nothing"];
  const [byNew, byOld] = r;
  const faults = [];
  if (byNew !== 1) faults.push(`L: the retagged post counted ${byNew} by its new TID, not 1`);
  if (byOld !== 0) faults.push(`L: the retagged post counted ${byOld} by its old TID, not 0`);
  return faults;
}

// [Kaori-Chani] Part M's faults: args 0, 2 and 4 as the second SetThingSpecial left them.
export function judgeM(rows) {
  const r = rows[0];
  if (!r) return ["M: logged nothing"];
  const want = M_READ.map((i) => M_ARGS[i]);
  if (r.join() === want.join()) return [];
  return [`M: the post's args read ${r.join(",")}, not ${want.join(",")}`];
}

// [Kaori-Chani] Part N's removal on its one client: a handle to the post first, then none left.
export function judgeNRemove(rows) {
  const r = rows[0];
  if (!r) return ["N: the removing script logged nothing"];
  const [handle, left] = r;
  const faults = [];
  if (!isRef(handle)) faults.push(`N: the removing client's handle to the post was ${handle}`);
  if (left !== 0) faults.push(`N: the post counted ${left} by its TID right after its removal`);
  return faults;
}

// [Kaori-Chani] Part N's faults on a client: its TID and class counts, a fresh handle, a class
// query, the hits of a trace through its spot and the bridge's rows, none where `gone`, else one.
export function judgeN(rows, listed, gone, when) {
  const r = rows[0];
  if (!r) return [`N: logged nothing ${when}`];
  const [byTid, byClass, handle, ofClass, hits, kept] = r;
  const want = gone ? 0 : 1;
  const faults = [];
  const counts = [byTid, byClass, handle, ofClass, hits, listed];
  if (counts.some((n) => n !== want))
    faults.push(`N: ${when} the post read TID ${byTid}, class ${byClass}, handle ${handle},`
      + ` class query ${ofClass}, trace ${hits}, bridge ${listed}, not ${want} each`);
  if (gone && kept !== 0) faults.push(`N: ${when} the handle kept before its removal read valid`);
  return faults;
}

// [Kaori-Chani] Part N's server faults: the post still there after its shake, and hurt by it.
export function judgeNServer(rows) {
  const r = rows[0];
  if (!r) return ["N: the server logged nothing after its shake"];
  const [count, hp] = r;
  if (count === 1 && hp < N_HEALTH) return [];
  return [`N: the server's post counted ${count} at health ${hp} after its shake`];
}

// [Kaori-Chani] The missile actions a client's [snap] report says had nothing to aim at.
export function castersOf(log) {
  let n = 0;
  for (const m of String(log).matchAll(/missile caster (\d+)/g)) n += Number(m[1]);
  return n;
}

// [Kaori-Chani] Part K's faults from a client's rows of its balls and their trail: a stop's burst
// stacks the tics a frame owes at one place, where a catch-up frame stacks two, now and then three;
// held, ball D lays none, so its lane alone may be empty.
export function judgeK(rows) {
  const faults = [];
  const at = (x) => Math.round(x * 10) / 10;
  [K_A, K_B, K_C, K_D].forEach(([, laneY], i) => {
    const inLane = (r) => Math.abs(r.y - laneY) <= K_LANE;
    const lane = rows.filter((r) => (r.c === "MwBallTrail") && inLane(r));
    const ball = rows.find((r) => (r.c !== "MwBallTrail") && inLane(r));
    if (lane.length === 0) {
      if (i < 3) faults.push(`K: no MwBallTrail in ball ${"ABCD"[i]}'s lane`);
      return;
    }
    let top = { n: 0, x: 0 };
    for (const t of lane) {
      const n = lane.filter((u) => Math.hypot(u.x - t.x, u.y - t.y) <= K_STACK).length;
      if (n > top.n) top = { n, x: t.x };
    }
    if (top.n > K_STACK_MAX) {
      const xs = lane.map((t) => t.x);
      faults.push(`K: ${top.n} MwBallTrail at x ${at(top.x)} in ball ${"ABCD"[i]}'s lane, not`
        + ` ${K_STACK_MAX} at most (its trail from x ${at(Math.max(...xs))} to`
        + ` ${at(Math.min(...xs))}, the ball ${ball ? `drawn at x ${at(ball.x)}` : "gone"})`);
    }
  });
  return faults;
}

// [Kaori-Chani] A client's rows of part K's balls and their trail, its own spawns included.
const K_CLASSES = ["MwBall", "MwBallLoop", "MwBallTrail"];
const ballRows = async (m) => (await actorRows(m.c, { all: true }))
  .filter((a) => K_CLASSES.includes(a.c));

// [Kaori-Chani] Each lane's ball's net id in the server's rows, 0 for none, read as part K
// launches, as a ball's row goes when it dies (c44d16).
export function kBallIds(rows) {
  const balls = (rows || []).filter((r) => (r.c !== "MwBallTrail") && K_CLASSES.includes(r.c));
  return [K_A, K_B, K_C, K_D].map(([, laneY]) => balls.find((r) => Math.abs(r.y - laneY)
    <= K_LANE)?.netid || 0);
}

// [Kaori-Chani] Under FUA_JUMPLOG=1, each client's draw lines since part K began, saved a file a
// client, and the ball ids kBallIds read at launch, for the result line (c44d12).
async function saveKLogs(set, from, label, ids) {
  const files = set.clients.map((m, i) => {
    const file = path.join(os.tmpdir(),
      `fua-netmirrorworld-${label.replace(/\W+/g, "-")}-k${i}.log`).replace(/\\/g, "/");
    fs.writeFileSync(file, `${jumpLines(readEngineLog(m.inst).slice(from.get(m))).join("\n")}\n`);
    return `${who(m)} ${file}`;
  });
  for (const m of set.clients) await cap.exec(m.c, "fua_snap_debug_jumplog 0", { quietMs: 120 });
  const named = ids.map((id, i) => `${"ABCD"[i]} ${id}`);
  return ` | K's ball ids: ${named.join(", ")}; K's draw logs: ${files.join(", ")}`;
}
// [Kaori-Chani] Whether a console's fua_gamethread answer says it is on, null if neither.
export const gameThreadOn = (text) => {
  const on = /"fua_gamethread" is "(true|false)"/.exec(String(text));
  return on ? on[1] === "true" : null;
};

// [Kaori-Chani] Part G's faults: what the sparker's mirror spawned by A_SpawnObject and
// A_SpawnProjectile, and by A_SpawnItemEx, the control, without which mirror spawns ran at all.
export function judgeG(rows) {
  const r = rows[0];
  if (!r) return ["G: logged nothing"];
  const [spark, shot, ex] = r;
  const faults = [];
  if (!(ex > 0)) faults.push("G: the A_SpawnItemEx control spawned no MwExSpark");
  if (!(spark > 0)) faults.push("G: A_SpawnObject spawned no MwSpark");
  if (!(shot > 0)) faults.push("G: A_SpawnProjectile spawned no MwShot");
  return faults;
}

// [Kaori-Chani] Part H's faults: the monster hurt out of view found by its net id and at the
// server's health HURT_AFTER tics after the wound.
export function judgeH(rows) {
  const r = rows[0];
  if (!r) return ["H: logged nothing"];
  const [byId, hp] = r;
  const want = ZOMBIE_HEALTH - HURT_DAMAGE;
  if (byId !== 1) return [`H: SetActivatorByNetID gave ${byId}`];
  if (hp !== want)
    return [`H: the monster hurt out of view read ${hp} after ${HURT_AFTER} tics, not ${want}`];
  return [];
}

// [Kaori-Chani] Part I's server faults: a tracer gone before the sum's end, or no smoke at all.
export function judgeIServer(rows) {
  const r = rows[0];
  if (!r) return ["I: the server logged no smoke count"];
  const [s, tracers] = r;
  if (tracers !== 2) return [`I: ${tracers} of the 2 tracers lasted the window on the server`];
  if (!(s > 0)) return [`I: the tracers made no smoke on the server (${s})`];
  return [];
}

// [Kaori-Chani] Part I's client faults: no smoke while the server's own count shows the tracer
// smoked, the server's own failure judged by judgeIServer.
export function judgeI(rows, server) {
  const s = server[0]?.[0];
  if (!(s > 0)) return [];
  const r = rows[0];
  if (!r) return ["I: logged nothing"];
  if (!(r[0] > 0) || (r[0] >= s * SMOKE_MAX))
    return [`I: ${r[0]} RevenantTracerSmoke on this client against ${s} on the server, not `
      + `more than 0 and under ${SMOKE_MAX} times`];
  return [];
}

// [Kaori-Chani] The cosmetic events a client's [snap] report says it received.
export function eventsReceived(log) {
  let n = 0;
  const line = /\[snap\] cosmetic events: (\d+) received/g;
  for (const m of String(log).matchAll(line)) n += Number(m[1]);
  return n;
}

// [Kaori-Chani] Part I's double: only the tracers spawn in its window, their smoke and puffs kept
// off the wire, so half a double's events (one a spawn, sum / SMOKE_LIFE or more) fails a client.
export function judgeIEvents(received, server) {
  const s = server[0]?.[0];
  if (!(s > 0)) return [];
  const spawns = Math.ceil(s / SMOKE_LIFE);
  if (received < spawns / 2) return [];
  return [`I: ${received} cosmetic events reached this client while the tracers smoked, against`
    + ` the ${spawns} or more smoke the server spawned, so it was sent what it makes itself`];
}

// [Kaori-Chani] The pistol's faults: every shot traced, and the shooter's trace hitting the monster
// on the server's hits, since a miss agrees by itself once the zombiemen are dead.
export function judgeShots(shots, bar) {
  const traced = shots.filter((s) => s.client !== null && s.client !== undefined);
  const hits = shots.filter((s) => s.server >= 0);
  const agreed = hits.filter((s) => s.client === s.server);
  const faults = [];
  if (shots.length < SHOTS - 2) faults.push(`D: the server counted ${shots.length} of ${SHOTS}`);
  if (!hits.length) faults.push("D: the server's shots hit no zombieman");
  const of = `of ${shots.length}`;
  if (traced.length < shots.length) faults.push(`D: the shooter traced ${traced.length} ${of}`);
  if (agreed.length < bar * hits.length)
    faults.push(`D: the shooter hit the same on ${agreed.length} of the server's ${hits.length}`);
  return faults;
}

// [Kaori-Chani] The shooter's [snap] shots and blood lines, each figure summed over the part.
export function shotTotals(log) {
  const t = { traced: 0, hit: 0, hitMirror: 0, predicted: 0, predictedMirror: 0, serverPuffs: 0,
    doubles: 0, doublesMirror: 0, bloodMirror: 0, bloodLegacy: 0, events: 0, lines: 0 };
  const shots = new RegExp("\\[snap\\] shots: (\\d+) traced, (\\d+) hit an actor"
    + " \\((\\d+) a mirror\\)"
    + " \\| (\\d+) puffs predicted on actors \\((\\d+) on mirrors\\) \\| (\\d+) server puffs"
    + " \\| (\\d+) doubles \\((\\d+) on mirrors\\)", "g");
  const keys = ["traced", "hit", "hitMirror", "predicted", "predictedMirror", "serverPuffs",
    "doubles", "doublesMirror"];
  for (const m of String(log).matchAll(shots)) {
    keys.forEach((k, i) => { t[k] += Number(m[i + 1]); });
    t.lines++;
  }
  for (const m of String(log).matchAll(/\[snap\] blood: (\d+) to mirror, (\d+) legacy/g)) {
    t.bloodMirror += Number(m[1]);
    t.bloodLegacy += Number(m[2]);
  }
  for (const m of String(log).matchAll(/\[snap\] events: (\d+) applied/g)) t.events += Number(m[1]);
  return t;
}

// [Kaori-Chani] The lane's plain puffs never doubled, its sound puffs each did with events off, by
// SpawnPuff or on a mirror at level 3, and none did with them on (judgeRouted's part).
export function judgePuffs({ plain, sound, zombies }, level, events = 0) {
  if (!plain.lines && !sound.lines) return ["D: the shooter printed no [snap] shots line"];
  const mirrors = level >= 3;
  const faults = [];
  for (const [t, what] of [[plain, "plain"], [sound, "sound"]]) {
    if (t.predicted < 1) faults.push(`D: the ${what} pistol predicted no puff on the post`);
    const on = mirrors ? t.predicted : 0;
    if (t.predictedMirror !== on)
      faults.push(`D: ${t.predictedMirror} of the ${what} puffs were on mirrors, not ${on}`);
  }
  if (plain.doubles) faults.push(`D: the plain puff doubled ${plain.doubles} times, not 0`);
  if (events >= 2) return [...faults, ...judgeRouted(sound, zombies)];
  if (sound.doubles !== sound.predicted)
    faults.push(`D: the sound puff doubled ${sound.doubles} of ${sound.predicted} times`);
  const onMirrors = mirrors ? sound.doubles : 0, got = sound.doublesMirror;
  if (got !== onMirrors)
    faults.push(`D: ${got} of the sound doubles were on mirrors, not ${onMirrors}`);
  const blood = mirrors ? zombies.bloodMirror : zombies.bloodLegacy;
  const body = mirrors ? "mirror" : "copy";
  if (!blood) faults.push(`D: no server blood reached a zombieman's ${body}`);
  return faults;
}

// [Kaori-Chani] With events on, the sound puff and blood travel as events: the shooter's client
// predicted its puff and is sent no second, and blood comes by no legacy command.
export function judgeRouted(sound, zombies) {
  const faults = [];
  if (sound.doubles)
    faults.push(`D: the sound puff doubled ${sound.doubles} of ${sound.predicted} times, not 0`);
  const old = zombies.bloodMirror + zombies.bloodLegacy;
  if (old) faults.push(`D: ${old} server blood came the old way, not as events`);
  if (!zombies.events) faults.push("D: no cosmetic event reached the shooter at the zombiemen");
  return faults;
}

// [Kaori-Chani] Each member's output after `command` on `by`'s console (the server's by default)
// and `tics` more tics, and up to MORE beyond while a member has printed no `tag` line.
async function heardAfter(set, members, command, tics, tag, by = set.server) {
  const heard = members.map((m) => [m, cap.listen(m.c)]);
  await cap.exec(by.c, command, { quietMs: 300 });
  await cap.waitTics(set.server.c, tics);
  const silent = () => heard.some(([, h]) => !rowsOf(h.text(), tag).length);
  for (let more = 0; more < MORE && silent(); more += 5) await cap.waitTics(set.server.c, 5);
  return new Map(heard.map(([m, h]) => { const t = h.text(); h.off(); return [m, t]; }));
}

// [Kaori-Chani] `command` on every client, then until each has written a report past it, and a
// second more for the report's last lines, as a busy client prints late.
async function reportNow(set, command) {
  const from = new Map(set.clients.map((m) => [m, readEngineLog(m.inst).length]));
  for (const m of set.clients) await cap.exec(m.c, command, { quietMs: 120 });
  const unreported = () => set.clients.some((m) =>
    !/\[snap\] /.test(readEngineLog(m.inst).slice(from.get(m))));
  for (let t = 0; t < MORE && unreported(); t += 5) await cap.waitTics(set.server.c, 5);
  await cap.waitTics(set.server.c, 35);
}

const report = async (c) => {
  const j = parseConsoleJson(await cap.exec(c, "fua_unlagged_report", cap.SLOW_COMMAND));
  return j && Array.isArray(j.shots) ? j : { shots: [] };
};

// [Kaori-Chani] The lane post shot once with each pistol and removed, the zombiemen standing
// behind it; returns where in the shooter's log each pistol's window lies.
async function fireLane(set, shooter, log) {
  const sc = set.server.c;
  const logged = () => log().length;
  // [Kaori-Chani] Until a shots line past `from` satisfies `seen`, then `tics` more, as a busy
  // client prints late and a double is counted only once the server's puff arrives.
  const settle = async (from, seen, tics) => {
    for (let t = 0; t < MORE && !seen(shotTotals(log().slice(from))); t += 5)
      await cap.waitTics(sc, 5);
    await cap.waitTics(sc, tics);
  };
  const shoot = async () => {
    await cap.exec(shooter.c, "+attack", { quietMs: 30 });
    await cap.sleep(60);
    await cap.exec(shooter.c, "-attack", { quietMs: 30 });
  };
  // [Kaori-Chani] Five seconds a switch, since a busy client takes the use late, and a shot from
  // the pistol it still holds would spread and could kill the zombiemen.
  const wield = async (weapon) => {
    await cap.exec(shooter.c, `use ${weapon}`, { quietMs: 120 });
    await cap.waitTics(sc, 175);
  };
  await cap.exec(sc, `puke ${N.LANE}`, { quietMs: 300 });
  await wield("MwPlainPistol");
  const plainFrom = logged();
  await shoot();
  await settle(plainFrom, (t) => t.predicted > 0, 105);
  await wield("MwSoundPistol");
  const soundFrom = logged();
  await shoot();
  await settle(soundFrom, (t) => t.doubles > 0, 105);
  const soundTo = logged();
  await cap.exec(sc, `puke ${N.LANE_REMOVE}`, { quietMs: 300 });
  await wield("Pistol");
  return { plainFrom, soundFrom, soundTo };
}

async function fireShots(set, shooter) {
  for (const c of [set.server.c, shooter.c])
    await cap.exec(c, "fua_unlagged_report reset", { quietMs: 120 });
  for (let i = 0; i < SHOTS; i++) {
    await cap.exec(shooter.c, "+attack", { quietMs: 30 });
    await cap.sleep(60);
    await cap.exec(shooter.c, "-attack", { quietMs: 30 });
    await cap.sleep(600);
  }
  await cap.waitTics(set.server.c, 70);
  return matchShots(await report(set.server.c), await report(shooter.c));
}

const PASSED = "every client found the server's barrels by net id, counted and traced them, its"
  + " shots agreed, a removed barrel's handle went stale, a fresh barrel was its activator, and"
  + " a wounded barrel and a dead monster read the server's health, a mirror ran its spawners, and"
  + " a wound out of view arrived within a tic, a Revenant's tracer smoked, and a seeker's trail"
  + " went on after its launcher, a ball's mirror spawned no flight trail after it stopped, and"
  + " a post retagged after its spawn was found by its new TID alone, and a post's args set"
  + " after its spawn read as the server's, and a post one client's script removed stayed gone"
  + " there alone until the server replaced it";

export async function judgeNetplay(set, label, { config }) {
  const sc = set.server.c;
  const faults = [];
  const add = (m, list) => faults.push(...list.map((f) => `${who(m)}: ${f}`));
  const each = (heard, judge) => { for (const [m, t] of heard) add(m, judge(t)); };
  await cap.waitTics(sc, 70);
  const all = (command, tics, tag) => heardAfter(set, set.clients, command, tics, tag);
  each(await all(`puke ${N.A}`, 105, "mwa"), (t) => judgeA(rowsOf(t, "mwa")));
  // [Kaori-Chani] Part G's sparker placed now, out of every later part's way, so a client that
  // draws seldom, its mirror advancing once a frame, has the whole run to spawn before G's read.
  await cap.exec(sc, `puke ${N.G}`, { quietMs: 300 });
  const steps = [{ script: N.C, tags: ["c"], server: false, tics: 70 },
    { script: N.D, tags: ["d"], server: false, tics: 70 }];
  for (const [m, logs] of await runSteps(set, steps, { server: false }))
    add(m, [...judgeC(rowsOf(logs.c, "mwc"), BARRELS.length), ...judgeD(rowsOf(logs.d, "mwd"))]);
  // [Kaori-Chani] God first, so nothing the shots wake can kill the shooter.
  const shooter = set.clients[0];
  const log = () => readEngineLog(shooter.inst);
  await cap.exec(shooter.c, "god", { quietMs: 120 });
  await cap.exec(shooter.c, "fua_snap_stats 1", { quietMs: 120 });
  const lane = await fireLane(set, shooter, log);
  add(shooter, judgeShots(await fireShots(set, shooter), config.agree));
  await cap.waitTics(sc, 70);
  const text = log();
  add(shooter, judgePuffs({ plain: shotTotals(text.slice(lane.plainFrom, lane.soundFrom)),
    sound: shotTotals(text.slice(lane.soundFrom, lane.soundTo)),
    zombies: shotTotals(text.slice(lane.soundTo)) }, serverLevel(config), serverEvents(config)));
  await cap.exec(shooter.c, `fua_snap_stats ${clientStats(config)}`, { quietMs: 120 });
  const heardE = cap.listen(sc);
  const keep = await all(`puke ${N.E_KEEP}`, 70, "mwe1");
  add(set.server, judgeEServer(rowsOf(heardE.text(), "mwes")));
  heardE.off();
  await cap.exec(sc, `puke ${N.E_REMOVE}`, { quietMs: 300 });
  await cap.waitTics(sc, 105);
  const read = await all(`puke ${N.E_READ}`, 70, "mwe2");
  for (const m of set.clients)
    add(m, judgeE(rowsOf(keep.get(m), "mwe1"), rowsOf(read.get(m), "mwe2")));
  each(await all(`puke ${N.B}`, 105, "mwb"), (t) => judgeB(rowsOf(t, "mwb")));
  // [Kaori-Chani] Five seconds before the read, since a health-only record out of view waits for
  // the two-second cosmetic clock and a busy client applies it late.
  each(await heardAfter(set, [set.server], `puke ${N.F}`, 175, "mwfs"),
    (t) => judgeFServer(rowsOf(t, "mwfs")));
  each(await all(`puke ${N.F_READ}`, 70, "mwf"), (t) => judgeF(rowsOf(t, "mwf")));
  each(await all(`puke ${N.G_READ}`, 70, "mwg"), (t) => judgeG(rowsOf(t, "mwg")));
  each(await all(`puke ${N.H}`, 70, "mwh"), (t) => judgeH(rowsOf(t, "mwh")));
  // [Kaori-Chani] One report clearing what came before part I's window and one after it, none
  // between, as a report a second stalls a client that draws in software past its smoke line.
  await reportNow(set, "fua_snap_stats 1");
  for (const m of set.clients) await cap.exec(m.c, "fua_snap_stats 60", { quietMs: 120 });
  const before = new Map(set.clients.map((m) => [m, readEngineLog(m.inst).length]));
  const heardServer = cap.listen(sc);
  await cap.exec(sc, `puke ${N.I}`, { quietMs: 300 });
  await cap.waitTics(sc, 35);
  const smoke = await all(`puke ${N.I_READ}`, SMOKE_TICS + 35, "mwi");
  const served = rowsOf(heardServer.text(), "mwis");
  heardServer.off();
  add(set.server, judgeIServer(served));
  each(smoke, (t) => judgeI(rowsOf(t, "mwi"), served));
  await reportNow(set, "fua_snap_stats 1");
  for (const m of set.clients) {
    add(m, judgeIEvents(eventsReceived(readEngineLog(m.inst).slice(before.get(m))), served));
    await cap.exec(m.c, `fua_snap_stats ${clientStats(config)}`, { quietMs: 120 });
  }
  await cap.exec(sc, `puke ${N.I_REMOVE}`, { quietMs: 300 });
  each(await all(`puke ${N.J}`, J_LEAD + J_TICS + 35, "mwj"), (t) => judgeJ(rowsOf(t, "mwj")));
  // [Kaori-Chani] Part K's window between two reports, as part I's, for its missile casters.
  await reportNow(set, "fua_snap_stats 1");
  for (const m of set.clients) await cap.exec(m.c, "fua_snap_stats 60", { quietMs: 120 });
  const beforeK = new Map(set.clients.map((m) => [m, readEngineLog(m.inst).length]));
  const casters = [];
  // [Kaori-Chani] Each client's own fua_gamethread, given back after part K, on if unread.
  const threaded = new Map();
  for (const m of set.clients)
    threaded.set(m, gameThreadOn(await cap.exec(m.c, "fua_gamethread", { quietMs: 200 })));
  // [Kaori-Chani] Each client's frames slowed to about K_STALL_US, owing 5 to 7 tics under the
  // 8-tic cap, with fua_gamethread off, which on a client holds input to 3 tics ahead.
  for (const m of set.clients) {
    await cap.exec(m.c, "fua_gamethread 0");
    await cap.exec(m.c, `fua_debug_framestall_us ${K_STALL_US}`);
  }
  // [Kaori-Chani] FUA_JUMPLOG=1 turns each client's draw log on for part K (c44d12).
  if (JUMPLOG)
    for (const m of set.clients) await cap.exec(m.c, "fua_snap_debug_jumplog 1", { quietMs: 120 });
  await cap.exec(sc, `puke ${N.K}`, { quietMs: 300 });
  const kIds = JUMPLOG ? kBallIds(await actorRows(set.server.c, { all: true })) : [];
  await cap.waitTics(sc, K_READ + 35);
  for (const m of set.clients) {
    await cap.exec(m.c, "fua_debug_framestall_us 0");
    await cap.exec(m.c, `fua_gamethread ${threaded.get(m) === false ? 0 : 1}`);
  }
  await reportNow(set, "fua_snap_stats 1");
  for (const m of set.clients) {
    add(m, judgeK(await ballRows(m)));
    casters.push(`${who(m)} ${castersOf(readEngineLog(m.inst).slice(beforeK.get(m)))}`);
    await cap.exec(m.c, `fua_snap_stats ${clientStats(config)}`, { quietMs: 120 });
  }
  const kLogs = JUMPLOG ? await saveKLogs(set, beforeK, label, kIds) : "";
  await cap.exec(sc, `puke ${N.L}`, { quietMs: 300 });
  await cap.waitTics(sc, L_LEAD + 35);
  each(await all(`puke ${N.L_READ}`, 70, "mwl"), (t) => judgeL(rowsOf(t, "mwl")));
  await cap.exec(sc, `puke ${N.M}`, { quietMs: 300 });
  await cap.waitTics(sc, 2 * M_LEAD + 35);
  each(await all(`puke ${N.M_READ}`, 70, "mwm"), (t) => judgeM(rowsOf(t, "mwm")));
  await partN(set, add);
  const late = await addClient(set, { role: "latejoin" });
  await cap.waitTics(sc, 70);
  each(await heardAfter(set, [late], `puke ${N.A}`, 105, "mwa"), (t) => judgeA(rowsOf(t, "mwa")));
  each(await heardAfter(set, [late], `puke ${N.F_READ}`, 70, "mwf"),
    (t) => judgeF(rowsOf(t, "mwf")));
  each(await heardAfter(set, [late], `puke ${N.G_READ}`, 70, "mwg"),
    (t) => judgeG(rowsOf(t, "mwg")));
  each(await heardAfter(set, [late], `puke ${N.L_READ}`, 70, "mwl"),
    (t) => judgeL(rowsOf(t, "mwl")));
  each(await heardAfter(set, [late], `puke ${N.M_READ}`, 70, "mwm"),
    (t) => judgeM(rowsOf(t, "mwm")));
  for (const [m, t] of await heardAfter(set, [late], `puke ${N.N_READ}`, 70, "mwn"))
    add(m, judgeN(rowsOf(t, "mwn"), await hidePostRows(m), false, "on joining"));
  // [Kaori-Chani] Part K's missile casters, reported and not judged: a stale record's hard resync
  // still lets a few run, which the jump hold does not reach.
  const res = result(label, faults, PASSED);
  return { ...res, line: `${res.line} | K's missile casters: ${casters.join(", ")}${kLogs}` };
}

// [Kaori-Chani] The bridge's rows of part N's class on a member, mirrors included.
const hidePostRows = async (m) =>
  (await actorRows(m.c)).filter((a) => a.c === "MwHidePost").length;

// [Kaori-Chani] Part N: the post spawned, removed by the first client's script alone, shaken by the
// server, looked for everywhere, then replaced by the server and looked for again.
async function partN(set, add) {
  const sc = set.server.c;
  const remover = set.clients[0];
  const look = async (command, tics, when, gone) => {
    for (const [m, t] of await heardAfter(set, set.clients, command, tics, "mwn"))
      add(m, judgeN(rowsOf(t, "mwn"), await hidePostRows(m), gone(m), when));
  };
  await cap.exec(sc, `puke ${N.N}`, { quietMs: 300 });
  await cap.waitTics(sc, N_LEAD);
  for (const [m, t] of await heardAfter(set, [remover], `puke ${N.CL_N_REMOVE}`, 5, "mwnr",
    remover))
    add(m, judgeNRemove(rowsOf(t, "mwnr")));
  const heardServer = cap.listen(sc);
  await look(`puke ${N.N_SHAKE}`, N_TICS + 35, "after its removal", (m) => m === remover);
  add(set.server, judgeNServer(rowsOf(heardServer.text(), "mwns")));
  heardServer.off();
  // [Kaori-Chani] A client makes the new mirror on a frame it draws, which a busy one does late.
  await cap.exec(sc, `puke ${N.N_REPLACE}`, { quietMs: 300 });
  await cap.waitTics(sc, N_REPLACED);
  await look(`puke ${N.N_READ}`, 70, "after the server replaced it", () => false);
}

const SHOOTER = { cl_clientsidepuffs: 1 };
const AT = (level, events) => ({ ...SNAP_SERVER_CVARS, fua_snap_nolegacy: level,
  ...(events === undefined ? {} : { fua_snap_cosmetic_events: events }) });
const config = (name, level, { events, ...extra } = {}) => ({ name, players: 1, observers: 1,
  serverCvars: AT(level, events), clientCvars: SHOOTER, agree: 0.9, ...extra });
// [Kaori-Chani] fua_snap_cosmetic_events' engine default, which a config that sets none runs.
export const EVENTS_DEFAULT = 2;
// [Kaori-Chani] The level and events setting the server runs, read from its cvars after a
// --matrix run has laid its own over the config's (configWithCvars).
export const serverLevel = (config) => Number(config.serverCvars.fua_snap_nolegacy);
export const serverEvents = (config) =>
  Number(config.serverCvars.fua_snap_cosmetic_events ?? EVENTS_DEFAULT);
// [Kaori-Chani] A client's own fua_snap_stats, its config's or a --matrix run's, which parts D
// and I change for their windows and give back after.
export const clientStats = (config) => Number(config.clientCvars.fua_snap_stats ?? 0);
// [Kaori-Chani] Level 3, where the barrels are mirrors, level 2, where legacy copies hold ids, all
// with cosmetic events on, and level 3 with them off, the old route kept as the A/B.
export const CONFIGS = [config("level3-lan", 3),
  config("level3-ping100", 3, { lag: "100", agree: 0.75 }), config("level2-lan", 2),
  config("level3-events0", 3, { events: 0 })];

runScenarioIfMain(import.meta.url, () => ({ name: "netmirrorworld", wad: buildNetMirrorWorldPk3(),
  maps: ["MAP01"], configs: CONFIGS, judgeNetplay }), compareNetplay);
