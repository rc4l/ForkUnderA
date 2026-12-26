// [Doruk-Aksoy] FUA_EFFECT (features/effects): effects taken off the thinker list into the pool, each map run with fua_effects on and off; exit 0 when a missile effect
// [Doruk-Aksoy] stops at a wall in its Death state without crossing a line's special, bounces off walls and floors, falls to the floor, counts down, dies, fades
// [Doruk-Aksoy] and vanishes in the sky as its actor does, when refused or named classes stay actors, an effect draws from the effects' stream and a refused one from the game's,
// [Doruk-Aksoy] a record checks range and sight and plays a sound where it stands while a looping sound is refused, the refusals judged again after a wad_reload, a record reads its user variables and its water level, a burst past the pool's limit costs its own classes and not what stood before it, a spawner is judged by what replaces the class it names, and when in a netgame the server holds none while each client holds its own.
//
// usage:  node scenarios/effects.mjs [port]
import fs from "node:fs";
import os from "node:os";
import path from "node:path";
import zlib from "node:zlib";
import { UdmfMap, wad, mapLumps, pk3 } from "../src/udmf.mjs";
import { SPECIAL, ENGINE_THING } from "../src/doomnums.mjs";
import { runScenarioIfMain, compareOfflineAndOnline, MUTE } from "../src/template.mjs";
import * as cap from "../src/capture.mjs";
import { slashed } from "../src/launch.mjs";
import { addPlayerStarts, result } from "../src/netacs.mjs";
import { SNAP_SERVER_CVARS } from "../src/netplay.mjs";
import { dmxSound } from "./mbfdehsounds.mjs";
import { acsScripts, callFunc, callSpecial, ACSF, PCD, SCRIPT } from "../src/acs.mjs";

const MARKER_TID = 50, NAMED_TID = 60;
const NUM = { puff: 20500, marker: 20501, lookDraws: 20518, gameDraws: 20519, near: 20521, far: 20522, seen: 20523, noisy: 20524, scripted: 20525, scriptWaits: 20526, scriptSpawner: 20527, scriptDraws: 20528, gravTokens: 20529, scriptStop: 20530,
  xfloorDropper: 20531, xfloorGun: 20532, lever: 20533, rider: 20534, riderUp: 20535, hanger: 20536, crushed: 20537,
  polyGun: 20538, polySlider: 20539, polyRest: 20540, polyMover: 20541,
  carried: 20542, floater: 20543, wetDropper: 20544, steady: 20545, burst: 20546, replaced: 20547, unreplaced: 20548 };
// [Doruk-Aksoy] MAP14's block with its solid 3D floor, MAP15's lowering, raising and crushing pads, and MAP17's carrying floor.
const TAG = { xfloor: 14, drop: 151, raise: 152, crush: 153, carry: 171, water: 18 };
export const NOISE = "zx/fxnoise";
// [Doruk-Aksoy] How far a record may stand from its actor's spot, since a record stops at the wall's hit point and an actor a step short of it.
export const NEAR = 8;
export const HOLD_TICS = 140;
// [Doruk-Aksoy] MAP19: the pool's limit (kMaxEffects), what stands before the burst, and the burst's classes and pieces of each, more than the limit holds.
export const POOL_CAP = 16384, STEADY = 3000, BURST_CLASSES = 6, BURST_EACH = 3000;

const actor = (head, props, states = []) => [`actor ${head}`, "{", ...props.map((p) => `\t${p}`),
  ...(states.length ? ["\tStates", "\t{", ...states.map((s) => (s.endsWith(":") ? `\t${s}` : `\t\t${s}`)), "\t}"] : []), "}"];
const EFFECT = ["FUA_EFFECT", "+NOINTERACTION"];
const SHOT = ["FUA_EFFECT", "+MISSILE", "Radius 2", "Height 2"];
const FLY = ["Spawn:", "BAL1 AB 2", "Loop", "Death:", "BAL1 C -1", "Stop"];
// [Doruk-Aksoy] A world actor that waits five tics, runs its actions once and stays.
const once = (head, actions) => actor(head, ["+NOINTERACTION"], ["Spawn:", "TNT1 A 5", ...actions.map((a) => `TNT1 A 0 ${a}`), "TNT1 A -1", "Stop"]);
// [Doruk-Aksoy] An effect that runs `script` on its second state, which shows C if the script set its Shown state and B if not.
const scripted = (head, script) => actor(head, EFFECT, ["Spawn:", "BAL1 A 1", `BAL1 A 1 ACS_NamedExecuteAlways("${script}", 0)`, "BAL1 B -1", "Stop", "Shown:", "BAL1 C -1", "Stop"]);
const fire = (cls) => `A_CustomMissile("${cls}", 32, 0, 0, CMF_AIMDIRECTION)`;
const spawnAt = (cls, x, z) => `A_SpawnItemEx("${cls}", ${x}, 0, ${z})`;
// [Doruk-Aksoy] The states that spawn `count` of each class, a hundred of each a tic.
const pour = (classes, count) => Array.from({ length: count / 100 }, () => [...classes.map((cls) => `TNT1 ${"A".repeat(100)} 0 ${spawnAt(cls, 64, 32)}`), "TNT1 A 1"]).flat();
const BURSTS = Array.from({ length: BURST_CLASSES }, (_, k) => `ZxFxBurst${k}`);
// [Doruk-Aksoy] The classes FUA_EFFECT refuses, each for one reason, as `fua_dev_effects` lists them.
export const REFUSED = ["ZxFxAcs", "ZxFxExplode", "ZxFxTrail", "ZxFxLit", "ZxFxSpawnsWorld", "ZxFxSpecialArg", "ZxFxSpawnsRefused", "ZxFxWindy", "ZxFxShootable"];

export const DECORATE = [
  ...actor("ZxFxSpark", [...SHOT, "Speed 8"], FLY),
  ...actor("ZxFxWorldBall", ["Projectile", "Radius 2", "Height 2", "Speed 8"], FLY),
  ...actor("ZxFxBouncer", [...SHOT, "Speed 16", "+HEXENBOUNCE", "BounceCount 3", "WallBounceFactor 1.0"], FLY),
  ...actor("ZxFxGrenade", [...SHOT, "Speed 6", "-NOGRAVITY", "+HEXENBOUNCE", "BounceCount 4", "BounceFactor 0.5"], FLY),
  ...actor("ZxFxDrop", ["FUA_EFFECT", "-NOGRAVITY", "Radius 2", "Height 2"], ["Spawn:", "BAL1 A -1", "Stop"]),
  ...actor("ZxFxTimed", [...EFFECT, "ReactionTime 5"], ["Spawn:", "BAL1 A 2 A_Countdown", "Loop", "Death:", "BAL1 C -1", "Stop"]),
  ...actor("ZxFxDies", EFFECT, ["Spawn:", "BAL1 A 10", "BAL1 A 1 A_Die", "Stop", "Death:", "BAL1 E -1", "Stop"]),
  ...actor("ZxFxFader", EFFECT, ["Spawn:", "BAL1 A 1 A_FadeOut(0.1)", "Loop"]),
  ...actor(`ZxFxPuff ${NUM.puff}`, [...EFFECT, "RenderStyle Add"], ["Spawn:", "BAL1 AB 4", "Loop"]),
  // [Doruk-Aksoy] The sky shots climb once their second state runs, as a first state's action waits for NoDelay.
  ...actor("ZxFxSkyShot", [...SHOT, "Speed 8"], ["Spawn:", "BAL1 A 1", "BAL1 A 0 A_ChangeVelocity(6, 0, 6, CVF_REPLACE)", "Fly:", "BAL1 AB 2", "Loop", "Death:", "BAL1 C -1", "Stop"]),
  ...actor("ZxFxSkyExplode : ZxFxSkyShot", ["+SKYEXPLODE"]),
  ...actor("ZxFxAcs", EFFECT, ["Spawn:", "BAL1 A 1", 'BAL1 A -1 ACS_NamedExecuteAlways("ZxFxNone", 99)', "Stop"]),
  ...actor("ZxFxExplode", EFFECT, ["Spawn:", "BAL1 A 1", "BAL1 A -1 A_Explode(0, 64)", "Stop"]),
  ...actor("ZxFxTrail", [...EFFECT, "+ROCKETTRAIL"], ["Spawn:", "BAL1 A -1", "Stop"]),
  ...actor("ZxFxLit", EFFECT, ["Spawn:", "BAL1 A -1", "Stop"]),
  ...actor("ZxFxWindy", [...EFFECT, "+WINDTHRUST"], ["Spawn:", "BAL1 A -1", "Stop"]),
  ...actor("ZxFxShootable", [...EFFECT, "+SHOOTABLE"], ["Spawn:", "BAL1 A -1", "Stop"]),
  ...actor("ZxFxSpawnsWorld", EFFECT, ["Spawn:", "BAL1 A 1", `BAL1 A -1 ${spawnAt("ZxFxWorldThing", 0, 0)}`, "Stop"]),
  ...actor("ZxFxSpecialArg", EFFECT, ["Spawn:", "BAL1 A 1", 'BAL1 A -1 A_SetScale(ACS_NamedExecuteWithResult("ZxFxNone"))', "Stop"]),
  ...actor("ZxFxSpawnsRefused", EFFECT, ["Spawn:", "BAL1 A 1", `BAL1 A -1 ${spawnAt("ZxFxRefusedChild", 0, 0)}`, "Stop"]),
  ...actor("ZxFxRefusedChild : ZxFxExplode", []),
  ...actor("ZxFxWorldThing", ["+NOINTERACTION"], ["Spawn:", "TNT1 A -1", "Stop"]),
  // [Doruk-Aksoy] Each draws a named stream every tic: an effect drifting east by its draws, and one A_Explode keeps an actor.
  ...actor(`ZxFxLookDraws ${NUM.lookDraws}`, EFFECT, ["Spawn:", "BAL1 A 1 A_ChangeVelocity(FRandom[ZxFxLook](1, 2), 0, 0, CVF_REPLACE)", "Loop"]),
  // [Doruk-Aksoy] Each shows B when a player is near or sees it, C when none is near; ZxFxNoisy sounds each second.
  ...actor(`ZxFxRangeNear ${NUM.near}`, EFFECT, ["Spawn:", "BAL1 A 1", 'BAL1 A 1 A_CheckRange(128, "Far")', "BAL1 B -1", "Stop", "Far:", "BAL1 C -1", "Stop"]),
  ...actor(`ZxFxRangeFar : ZxFxRangeNear ${NUM.far}`, []),
  ...actor(`ZxFxSeen ${NUM.seen}`, EFFECT, ["Spawn:", "BAL1 A 1", 'BAL1 A 1 A_CheckSightOrRange(64, "Unseen")', "BAL1 B -1", "Stop", "Unseen:", "BAL1 C -1", "Stop"]),
  ...actor(`ZxFxNoisy ${NUM.noisy}`, EFFECT, ["Spawn:", "BAL1 A 1", "Noise:", `BAL1 A 35 A_PlaySound("${NOISE}", CHAN_BODY, 1.0, false, ATTN_NONE)`, "Loop"]),
  ...actor("ZxFxLoopSound", EFFECT, ["Spawn:", `BAL1 A -1 A_PlaySound("${NOISE}", CHAN_BODY, 1.0, true)`, "Stop"]),
  ...actor("ZxFxLoopFlag", EFFECT, ["Spawn:", `BAL1 A -1 A_StartSound("${NOISE}", CHAN_BODY, CHANF_LOOP)`, "Stop"]),
  ...actor(`ZxFxGameDraws ${NUM.gameDraws}`, EFFECT, ["Spawn:", "BAL1 A 1 A_Explode(0, 64)", "Shake:", "BAL1 A 1 A_SetScale(FRandom[ZxFxGame](0.5, 1.0))", "Loop"]),
  // [Doruk-Aksoy] MAP12's scripts: one cosmetic, one that waits, one that sets another actor's state, and a spawner of the last.
  ...scripted(`ZxFxScripted ${NUM.scripted}`, "ZxFxCosmetic"),
  ...scripted(`ZxFxScriptWaits ${NUM.scriptWaits}`, "ZxFxWaits"),
  ...scripted("ZxFxScriptOther", "ZxFxOther"),
  // [Doruk-Aksoy] Its script sends it every other tic into a state that draws a named stream, which its actor must draw from the effects' stream too.
  ...actor(`ZxFxScriptDraws ${NUM.scriptDraws}`, EFFECT, ["Spawn:", "BAL1 A 1", "Run:", 'BAL1 A 1 ACS_NamedExecuteAlways("ZxFxCosmetic", 0)', "BAL1 B -1", "Stop",
    "Shown:", "BAL1 C 1 A_SetScale(FRandom[ZxFxShown](0.5, 1.0))", "Goto Run"]),
  // [Doruk-Aksoy] Spawned mid-tic drifting east 4 a tic, it starts its stopping script in its first tic, which runs a move later, so it stops 8 east.
  ...actor("ZxFxScriptStop", EFFECT, ["Spawn:", "BAL1 A 1", 'BAL1 A -1 ACS_NamedExecuteAlways("ZxFxCosmetic", 0)', "Stop", "Shown:", "BAL1 C -1 A_Stop", "Stop"]),
  ...once(`ZxFxScriptStopper ${NUM.scriptStop}`, ['A_SpawnItemEx("ZxFxScriptStop", 0, 0, 0, 4)']),
  ...actor(`ZxFxScriptSpawner ${NUM.scriptSpawner}`, EFFECT, ["Spawn:", "BAL1 A 1", `BAL1 A -1 ${spawnAt("ZxFxScriptOther", 0, 0)}`, "Stop"]),
  // [Doruk-Aksoy] MAP13: gravity off after its first tic's fall is stopped, so it floats where spawned; a token given, checked and taken, ending on C.
  ...actor("ZxFxFloaty", ["FUA_EFFECT", "-NOGRAVITY", "Radius 2", "Height 2"], ["Spawn:", "BAL1 A 1 NoDelay A_SetGravity(0)", "BAL1 A -1 A_Stop", "Stop"]),
  ...actor("ZxFxTokenItem : Inventory", ["Inventory.MaxAmount 1"]),
  ...actor("ZxFxCustomItem : CustomInventory", [], ["Pickup:", "TNT1 A 0", "Stop"]),
  ...[1, 2, 3, 4, 5].flatMap((n) => actor(`ZxFxTok${n} : Inventory`, [])),
  ...actor("ZxFxToken", EFFECT, ["Spawn:", "BAL1 A 1", 'BAL1 A 1 A_JumpIfInventory("ZxFxTokenItem", 1, "Had")', 'BAL1 A 1 A_GiveInventory("ZxFxTokenItem", 1)',
    'BAL1 A 1 A_JumpIfInventory("ZxFxTokenItem", 1, "Has")', "BAL1 B -1", "Stop", "Has:", 'BAL1 A 1 A_TakeInventory("ZxFxTokenItem", 1)',
    'BAL1 A 1 A_JumpIfInventory("ZxFxTokenItem", 1, "Had")', "BAL1 C -1", "Stop", "Had:", "BAL1 E -1", "Stop"]),
  ...actor("ZxFxTokenTarget", EFFECT, ["Spawn:", "BAL1 A 1", 'BAL1 A -1 A_GiveInventory("ZxFxTokenItem", 1, AAPTR_TARGET)', "Stop"]),
  ...actor("ZxFxTokenCustom", EFFECT, ["Spawn:", "BAL1 A 1", 'BAL1 A -1 A_GiveInventory("ZxFxCustomItem", 1)', "Stop"]),
  ...actor("ZxFxTokenMany", EFFECT, ["Spawn:", "BAL1 A 1", ...[1, 2, 3, 4, 5].map((n) => `BAL1 A 1 A_JumpIfInventory("ZxFxTok${n}", 1, "Spawn")`), "BAL1 A -1", "Stop"]),
  // [Doruk-Aksoy] And ThrustThingZ and ThrustThing on itself, 4 units a tic up or east for four tics, then stopped; on another TID it stays an actor.
  ...actor("ZxFxThrustUp", EFFECT, ["Spawn:", "BAL1 A 1", "BAL1 A 4 ThrustThingZ(0, 16, 0, 0)", "BAL1 B -1 A_Stop", "Stop"]),
  ...actor("ZxFxThrustSide", EFFECT, ["Spawn:", "BAL1 A 1", "BAL1 A 4 ThrustThing(0, 4, 0, 0)", "BAL1 B -1 A_Stop", "Stop"]),
  ...actor("ZxFxThrustOther", EFFECT, ["Spawn:", "BAL1 A 1", "BAL1 A -1 ThrustThingZ(5, 16, 0, 0)", "Stop"]),
  // [Doruk-Aksoy] A corpse that falls 32 units and, landed, goes to its Crash state as AActor::Tick's Crash sends it.
  ...actor("ZxFxCorpse", ["FUA_EFFECT", "-NOGRAVITY", "+CORPSE", "Radius 2", "Height 2"], ["Spawn:", "BAL1 A 1", "Loop", "Crash:", "BAL1 D -1", "Stop"]),
  // [Doruk-Aksoy] A_CustomMissile aimed at its target spawns nothing without one, which a record lacks, so it stays an actor; aimed along its angle it pools.
  ...actor("ZxFxAimChild", EFFECT, ["Spawn:", "BAL1 C -1", "Stop"]),
  ...actor("ZxFxAimed", EFFECT, ["Spawn:", "BAL1 A 1", 'BAL1 A -1 A_CustomMissile("ZxFxAimChild")', "Stop"]),
  ...actor("ZxFxAimedDir", EFFECT, ["Spawn:", "BAL1 A 1", 'BAL1 A -1 A_CustomMissile("ZxFxAimChild", 0, 0, 0, CMF_AIMDIRECTION)', "Stop"]),
  ...once(`ZxFxGravTokens ${NUM.gravTokens}`, [spawnAt("ZxFxFloaty", 0, 96), spawnAt("ZxFxToken", 64, 32), spawnAt("ZxFxTokenTarget", 128, 32),
    spawnAt("ZxFxTokenCustom", 192, 32), spawnAt("ZxFxTokenMany", 256, 32), spawnAt("ZxFxThrustUp", 320, 32), spawnAt("ZxFxThrustSide", 384, 32),
    spawnAt("ZxFxThrustOther", 448, 32), spawnAt("ZxFxCorpse", 512, 32),
    spawnAt("ZxFxAimed", 576, 32), spawnAt("ZxFxAimedDir", 640, 32)]),
  // [Doruk-Aksoy] MAP14: one drifting east over a 3D floor lands on its top, and a shot into its side explodes there.
  ...actor("ZxFx3dDrop", ["FUA_EFFECT", "-NOGRAVITY", "Radius 2", "Height 2"], ["Spawn:", "BAL1 A -1", "Stop"]),
  ...actor("ZxFx3dShot", [...SHOT, "Speed 8"], FLY),
  ...once(`ZxFx3dDropper ${NUM.xfloorDropper}`, ['A_SpawnItemEx("ZxFx3dDrop", 0, 0, 96, 1)']),
  ...once(`ZxFx3dGun ${NUM.xfloorGun}`, [fire("ZxFx3dShot")]),
  // [Doruk-Aksoy] MAP15: what moves with sectors rides a lowering and a raising floor, a corpse under a lowering ceiling grinds into Crush, and one in no sector's walk hangs.
  ...actor(`ZxFxRider ${NUM.rider}`, ["FUA_EFFECT", "-NOGRAVITY", "+MOVEWITHSECTOR", "Radius 2", "Height 2"], ["Spawn:", "BAL1 A -1", "Stop"]),
  ...actor(`ZxFxRiderUp : ZxFxRider ${NUM.riderUp}`, []),
  ...actor(`ZxFxHanger ${NUM.hanger}`, ["FUA_EFFECT", "-NOGRAVITY", "Radius 2", "Height 2"], ["Spawn:", "BAL1 A -1", "Stop"]),
  ...actor(`ZxFxCrushed ${NUM.crushed}`, ["FUA_EFFECT", "-NOGRAVITY", "+MOVEWITHSECTOR", "+CORPSE", "Health 0", "Radius 2", "Height 16"],
    ["Spawn:", "BAL1 A -1", "Stop", "Crush:", "BAL1 E -1", "Stop"]),
  ...once(`ZxFxLever ${NUM.lever}`, [`Floor_LowerByValue(${TAG.drop}, 16, 64)`, `Floor_RaiseByValue(${TAG.raise}, 16, 32)`, `Ceiling_LowerByValue(${TAG.crush}, 16, 120)`]),
  // [Doruk-Aksoy] MAP16: a shot and a slider stop at a polyobject's wall, which moves through a resting effect once both have.
  ...actor("ZxFxPolyShot", [...SHOT, "Speed 8"], FLY),
  ...actor("ZxFxPolySlide", ["FUA_EFFECT", "-NOGRAVITY", "Radius 2", "Height 2"], ["Spawn:", "BAL1 A -1", "Stop"]),
  ...actor(`ZxFxPolyRest ${NUM.polyRest}`, ["FUA_EFFECT", "-NOGRAVITY", "Radius 2", "Height 2"], ["Spawn:", "BAL1 A -1", "Stop"]),
  ...once(`ZxFxPolyGun ${NUM.polyGun}`, [fire("ZxFxPolyShot")]),
  ...once(`ZxFxPolySlider ${NUM.polySlider}`, ['A_SpawnItemEx("ZxFxPolySlide", 0, 0, 32, 4)']),
  // [Doruk-Aksoy] Its first state is one tic, since a map thing's first state lasts a random part of its tics, which let the wall leave before either arrived.
  // [Doruk-Aksoy] MAP17: one resting on a carrying floor rides it off its end, and one floating over it stays.
  ...actor(`ZxFxCarried ${NUM.carried}`, ["FUA_EFFECT", "-NOGRAVITY", "Radius 2", "Height 2"], ["Spawn:", "BAL1 A -1", "Stop"]),
  ...actor(`ZxFxFloater ${NUM.floater}`, ["FUA_EFFECT", "Radius 2", "Height 2"], ["Spawn:", "BAL1 A -1", "Stop"]),
  // [Doruk-Aksoy] MAP18: one whose user variable a script set before it became a record reads it, and one falling into swimmable water reads its waterlevel.
  ...actor("ZxFxUserVar", [...EFFECT, "var int user_go;"], ["Spawn:", "BAL1 A 1", 'BAL1 A 0 A_JumpIf(user_go == 7, "Kept")', "BAL1 B -1", "Stop", "Kept:", "BAL1 C -1", "Stop"]),
  ...actor("ZxFxWet", ["FUA_EFFECT", "-NOGRAVITY", "Radius 2", "Height 2"], ["Spawn:", 'BAL1 A 1 A_JumpIf(waterlevel > 2, "Wet")', "Loop", "Wet:", "BAL1 D -1", "Stop"]),
  ...once(`ZxFxWetDropper ${NUM.wetDropper}`, [spawnAt("ZxFxWet", 0, 100)]),
  // [Doruk-Aksoy] MAP19: the steady ones at the start, then after 60 tics six classes together.
  ...actor("ZxFxSteady", EFFECT, ["Spawn:", "BAL1 A -1", "Stop"]),
  ...BURSTS.flatMap((cls) => actor(`${cls} : ZxFxSteady`, [])),
  ...actor(`ZxFxSteadyGun ${NUM.steady}`, ["+NOINTERACTION"], ["Spawn:", "TNT1 A 1", ...pour(["ZxFxSteady"], STEADY), "TNT1 A -1", "Stop"]),
  ...actor(`ZxFxBurstGun ${NUM.burst}`, ["+NOINTERACTION"], ["Spawn:", "TNT1 A 1", "TNT1 A 60", ...pour(BURSTS, BURST_EACH), "TNT1 A -1", "Stop"]),
  // [Doruk-Aksoy] MAP20: one spawns a plain class that an effect replaces, the other an effect that a plain actor replaces.
  ...actor("ZxFxOldBall", ["+NOINTERACTION"], ["Spawn:", "BAL1 A -1", "Stop"]),
  ...actor("ZxFxNewBall : ZxFxOldBall replaces ZxFxOldBall", ["FUA_EFFECT"]),
  ...actor("ZxFxOldSpark", EFFECT, ["Spawn:", "BAL1 A -1", "Stop"]),
  ...actor("ZxFxNewSpark replaces ZxFxOldSpark", ["+NOINTERACTION"], ["Spawn:", "BAL1 B -1", "Stop"]),
  ...actor(`ZxFxSpawnsReplaced ${NUM.replaced}`, EFFECT, ["Spawn:", "BAL1 A 1", `BAL1 A -1 ${spawnAt("ZxFxOldBall", 64, 0)}`, "Stop"]),
  ...actor(`ZxFxSpawnsUnreplaced ${NUM.unreplaced}`, EFFECT, ["Spawn:", "BAL1 A 1", `BAL1 A -1 ${spawnAt("ZxFxOldSpark", 64, 0)}`, "Stop"]),
  ...actor(`ZxFxPolyMover ${NUM.polyMover}`, ["+NOINTERACTION"], ["Spawn:", "TNT1 A 1", "TNT1 A 60", "TNT1 A -1 Polyobj_Move(1, 8, 0, 64)", "Stop"]),
  ...actor(`ZxFxMarker ${NUM.marker}`, ["+NOINTERACTION"], ["Spawn:", "BAL1 A -1", "Stop"]),
  ...actor("ZxFxNetPuff", EFFECT, ["Spawn:", "BAL1 A 1 A_FadeOut(0.01)", "Loop"]),
  ...actor("ZxFxNetSpawner 20517", ["+NOINTERACTION"], ["Spawn:", `TNT1 A 35 ${spawnAt("ZxFxNetPuff", 0, 32)}`, "Loop"]),
  ...once("ZxFxFireSpark 20510", [fire("ZxFxSpark")]),
  ...once("ZxFxFireWorld 20511", [fire("ZxFxWorldBall")]),
  ...once("ZxFxFireBouncer 20512", [fire("ZxFxBouncer")]),
  ...once("ZxFxFireGrenade 20513", [fire("ZxFxGrenade"), spawnAt("ZxFxDrop", 0, 96)]),
  ...once("ZxFxTimers 20514", [spawnAt("ZxFxTimed", 0, 32), spawnAt("ZxFxDies", 64, 32), spawnAt("ZxFxFader", 128, 32), spawnAt("ZxFxPuff", 192, 32)]),
  ...once("ZxFxRefusals 20515", REFUSED.map((cls, i) => spawnAt(cls, i * 48, 32))),
  ...once("ZxFxFireSky 20516", [fire("ZxFxSkyShot"), fire("ZxFxSkyExplode")]),
].join("\n") + "\n";

// [Doruk-Aksoy] SetActorState(tid, "Shown"), its result dropped, as ACC compiles it.
const setShown = (tid) => [PCD.PUSHNUMBER, tid, PCD.PUSHNUMBER, 0, PCD.TAGSTRING, PCD.PUSHNUMBER, 0, PCD.SETACTORSTATE, PCD.DROP];
export const SCRIPT_STRINGS = ["Shown", "fua_effects"];
// [Doruk-Aksoy] MAP12's named scripts: if (GetCVar("fua_effects") >= 0) its activator shows; after a tic's wait; or tid 5, which no actor has.
export const SCRIPTS = [
  { name: "ZxFxCosmetic", type: SCRIPT.CLOSED, code: (start) => {
    const head = [PCD.PUSHNUMBER, 1, PCD.TAGSTRING, PCD.GETCVAR, PCD.PUSHNUMBER, 0, PCD.GE, PCD.IFNOTGOTO];
    const body = setShown(0);
    return [...head, 8 + 4 * (start + head.length + 1 + body.length), ...body, PCD.TERMINATE];
  } },
  { name: "ZxFxWaits", type: SCRIPT.CLOSED, code: [PCD.PUSHNUMBER, 1, PCD.DELAY, ...setShown(0), PCD.TERMINATE] },
  { name: "ZxFxOther", type: SCRIPT.CLOSED, code: [...setShown(5), PCD.TERMINATE] },
];

// [Doruk-Aksoy] MAP18's open script: SpawnForced("ZxFxUserVar", 640, 256, 32, 70), SetUserVariable(70, "user_go", 7), then Thing_ChangeTID(70, 0), so its first tick finds no tid.
const SET_USER_VARIABLE = 24, USER_TID = 70;
export const USER_STRINGS = ["ZxFxUserVar", "user_go"];
export const USER_SCRIPTS = [{ number: 1, type: SCRIPT.OPEN, code: [
  ...callFunc(ACSF.SpawnForced, [0, 640 << 16, 256 << 16, 32 << 16, USER_TID, 0]), PCD.DROP,
  ...callFunc(SET_USER_VARIABLE, [USER_TID, 1, 7]), PCD.DROP,
  ...callSpecial(SPECIAL.Thing_ChangeTID, [USER_TID, 0]), PCD.TERMINATE] }];

// [Doruk-Aksoy] ZxFxLit's light, which keeps it an actor.
export const GLDEFS = "pointlight ZXFXLIGHT\n{\n\tcolor 1.0 0.5 0.0\n\tsize 32\n}\nobject ZxFxLit\n{\n\tframe BAL1A { light ZXFXLIGHT }\n}\n";

// [Doruk-Aksoy] Each map: its title, the things it places at (x, y), whether its middle line removes the marker when a missile crosses it, whether its ceiling is sky, and what its rows must show.
// [Doruk-Aksoy] A row's `kind` "effect" is a pool record with fua_effects on and an actor with it off; "actor" is an actor either way; `gone` means no row.
export const MAPS = {
  MAP01: { title: "A wall stops an effect, its line not crossed", things: [[NUM.marker, 900, 64, { id: MARKER_TID }], [20510, 128, 256]], line: true,
    want: [{ cls: "ZxFxSpark", kind: "effect", frame: "BAL1C", x: [1024 - 4 - NEAR, 1024] }], marker: true },
  MAP02: { title: "A world missile crosses the line", things: [[NUM.marker, 900, 64, { id: MARKER_TID }], [20511, 128, 256]], line: true, want: [], marker: false },
  MAP03: { title: "Bounces off walls", things: [[20512, 512, 256]], want: [{ cls: "ZxFxBouncer", kind: "effect", frame: "BAL1C" }] },
  MAP04: { title: "Bounces off the floor, falls to it", things: [[20513, 128, 256]],
    want: [{ cls: "ZxFxGrenade", kind: "effect", frame: "BAL1C" }, { cls: "ZxFxDrop", kind: "effect", frame: "BAL1A", z: [0, 0] }] },
  MAP05: { title: "Counts down, dies, fades", things: [[20514, 128, 256]],
    want: [{ cls: "ZxFxTimed", kind: "effect", frame: "BAL1C" }, { cls: "ZxFxDies", kind: "effect", frame: "BAL1E" }, { cls: "ZxFxFader", gone: true }, { cls: "ZxFxPuff", kind: "effect", loops: true }] },
  MAP06: { title: "Refused and named stay actors", things: [[20515, 128, 256], [NUM.puff, 512, 128, { id: NAMED_TID }], [NUM.puff, 512, 384]],
    want: [...REFUSED.map((cls) => ({ cls, kind: "actor" })), { cls: "ZxFxPuff", kinds: ["actor", "effect"], loops: true }], refused: [...REFUSED, "ZxFxRefusedChild"], reload: true },
  MAP07: { title: "The sky takes a shot, or it explodes there", things: [[20516, 128, 256]], sky: true,
    want: [{ cls: "ZxFxSkyShot", gone: true }, { cls: "ZxFxSkyExplode", kind: "effect", frame: "BAL1C", z: [128 - 2 - NEAR, 128] }] },
  MAP08: { title: "A netgame", things: [[20517, 512, 256]], want: [{ cls: "ZxFxNetPuff", kind: "effect", some: true }], apart: true },
  MAP09: { title: "An effect draws from the effects' stream", things: [[NUM.lookDraws, 512, 256]], want: [{ cls: "ZxFxLookDraws", kind: "effect", x: [600, 1023] }],
    draws: { moved: [], held: ["ZxFxLook"] }, apart: true },
  MAP10: { title: "A refused effect draws from the game's", things: [[NUM.gameDraws, 512, 256]], want: [{ cls: "ZxFxGameDraws", kind: "actor" }], refused: ["ZxFxGameDraws"],
    draws: { moved: ["ZxFxGame"], held: [] } },
  MAP11: { title: "Range, sight and sound", things: [[NUM.near, 96, 96], [NUM.far, 900, 448], [NUM.seen, 900, 64], [NUM.noisy, 512, 256]],
    want: [{ cls: "ZxFxRangeNear", kind: "effect", frame: "BAL1B" }, { cls: "ZxFxRangeFar", kind: "effect", frame: "BAL1C" },
      { cls: "ZxFxSeen", kind: "effect", frame: "BAL1B" }, { cls: "ZxFxNoisy", kind: "effect" }],
    refused: ["ZxFxLoopSound", "ZxFxLoopFlag"], sounds: [{ name: NOISE, x: 512, y: 256 }] },
  MAP12: { title: "A cosmetic script runs, others refuse", things: [[NUM.scripted, 256, 256], [NUM.scriptWaits, 640, 256], [NUM.scriptSpawner, 800, 256], [NUM.scriptDraws, 384, 128], [NUM.scriptStop, 128, 384]], behavior: true,
    want: [{ cls: "ZxFxScripted", kind: "effect", frame: "BAL1C" }, { cls: "ZxFxScriptWaits", kind: "actor", frame: "BAL1C" },
      { cls: "ZxFxScriptSpawner", kind: "actor", frame: "BAL1A" }, { cls: "ZxFxScriptOther", kind: "actor", frame: "BAL1B" },
      { cls: "ZxFxScriptDraws", kind: "effect", loops: true }, { cls: "ZxFxScriptStop", kind: "effect", frame: "BAL1C", x: [136, 136] }],
    refused: ["ZxFxScriptWaits", "ZxFxScriptOther", "ZxFxScriptSpawner"], draws: { moved: [], held: ["ZxFxShown"] } },
  MAP13: { title: "Gravity set, tokens kept, thrust on itself, a corpse crashes, a targeted missile refused", things: [[NUM.gravTokens, 128, 256]],
    want: [{ cls: "ZxFxFloaty", kind: "effect", frame: "BAL1A", z: [96, 96] }, { cls: "ZxFxToken", kind: "effect", frame: "BAL1C" },
      { cls: "ZxFxTokenTarget", kind: "actor" }, { cls: "ZxFxTokenCustom", kind: "actor" }, { cls: "ZxFxTokenMany", kind: "actor" },
      { cls: "ZxFxThrustUp", kind: "effect", frame: "BAL1B", z: [44, 56] }, { cls: "ZxFxThrustSide", kind: "effect", frame: "BAL1B", x: [524, 536] },
      { cls: "ZxFxThrustOther", kind: "actor" }, { cls: "ZxFxCorpse", kind: "effect", frame: "BAL1D", z: [0, 0] },
      { cls: "ZxFxAimed", kind: "actor" }, { cls: "ZxFxAimedDir", kind: "effect" }],
    refused: ["ZxFxTokenTarget", "ZxFxTokenCustom", "ZxFxTokenMany", "ZxFxThrustOther", "ZxFxAimed"] },
  MAP14: { title: "A 3D floor holds an effect up and stops a shot", things: [[NUM.xfloorDropper, 352, 256], [NUM.xfloorGun, 128, 160]],
    build: (m, west) => solidXFloor(m, west, [256, 128, 448, 384], TAG.xfloor, 16, 48),
    want: [{ cls: "ZxFx3dDrop", kind: "effect", z: [48, 48] }, { cls: "ZxFx3dShot", kind: "effect", frame: "BAL1C", x: [256 - 4 - NEAR, 256] }] },
  MAP15: { title: "Effects ride lifts as their actors do, and a corpse is crushed",
    things: [[NUM.lever, 64, 256], [NUM.rider, 192, 192], [NUM.hanger, 224, 224], [NUM.riderUp, 384, 192], [NUM.crushed, 384, 384]],
    build: (m, west) => {
      for (const [x0, y0, x1, y1, id] of [[128, 128, 256, 256, TAG.drop], [320, 128, 448, 256, TAG.raise], [320, 320, 448, 448, TAG.crush]]) m.block(x0, y0, x1, y1, { ...LANE, id }, west);
    },
    want: [{ cls: "ZxFxRider", kind: "effect", z: [-64, -64] }, { cls: "ZxFxRiderUp", kind: "effect", z: [32, 32] },
      { cls: "ZxFxHanger", kind: "effect", z: [0, 0] }, { cls: "ZxFxCrushed", kind: "effect", frame: "BAL1E" }] },
  MAP16: { title: "A polyobject stops effects and passes through them, as it does their actors",
    things: [[NUM.polyGun, 640, 256], [NUM.polySlider, 700, 288], [NUM.polyRest, 800, 224], [NUM.polyMover, 64, 128]],
    build: (m) => polyWall(m, 768, 256),
    want: [{ cls: "ZxFxPolyShot", kind: "effect", frame: "BAL1C", x: [764 - 4 - NEAR, 764] }, { cls: "ZxFxPolySlide", kind: "effect", x: [764 - 2 - NEAR, 764] },
      { cls: "ZxFxPolyRest", kind: "effect", x: [800, 800] }] },
  MAP17: { title: "A scrolling floor carries what rests on it, as it does their actors",
    things: [[NUM.carried, 288, 256], [NUM.floater, 320, 192]],
    build: (m, west) => carrier(m, west, [256, 128, 448, 384], TAG.carry, 64),
    want: [{ cls: "ZxFxCarried", kind: "effect", x: [449, 520] }, { cls: "ZxFxFloater", kind: "effect", x: [320, 320] }] },
  MAP18: { title: "A record keeps its user variables and measures its water, as its actor does", things: [[NUM.wetDropper, 352, 256]],
    behavior: { scripts: USER_SCRIPTS, strings: USER_STRINGS }, build: (m, west) => swimmableXFloor(m, west, [256, 128, 448, 384], TAG.water, 0, 64),
    want: [{ cls: "ZxFxUserVar", kind: "effect", frame: "BAL1C" }, { cls: "ZxFxWet", kind: "effect", frame: "BAL1D", z: [0, 0] }] },
  MAP19: { title: "A burst past the pool's limit costs its own classes", things: [[NUM.steady, 128, 256], [NUM.burst, 512, 256]], want: [], crowd: true, apart: true },
  MAP20: { title: "A spawner is judged by what replaces the class it names", things: [[NUM.replaced, 128, 256], [NUM.unreplaced, 512, 256]],
    want: [{ cls: "ZxFxSpawnsReplaced", kind: "effect" }, { cls: "ZxFxNewBall", kind: "effect" }, { cls: "ZxFxSpawnsUnreplaced", kind: "actor" }],
    stands: ["ZxFxNewSpark"],
    refused: ["ZxFxSpawnsUnreplaced"] },
};

const LANE = { heightfloor: 0, heightceiling: 128, texturefloor: "FLOOR4_8", textureceiling: "CEIL3_5", lightlevel: 192 };

// [Doruk-Aksoy] A block of the lane holding a 3D floor of `type` (1 solid, 2 swimmable) from bottom to top, its control sector a room of its own.
function xFloor(m, outer, [x0, y0, x1, y1], tag, bottom, top, type) {
  m.block(x0, y0, x1, y1, { ...LANE, id: tag }, outer);
  m.room(2000, 2000, 2064, 2064, { ...LANE, heightfloor: bottom, heightceiling: top }, (edge) => (edge === "south"
    ? { side: { texturemiddle: "STARTAN2" }, line: { special: SPECIAL.Sector_Set3DFloor, arg0: tag, arg1: type, arg2: 0, arg3: 255 } }
    : { side: { texturemiddle: "STARTAN2" } }));
}
const solidXFloor = (m, outer, box, tag, bottom, top) => xFloor(m, outer, box, tag, bottom, top, 1);
const swimmableXFloor = (m, outer, box, tag, bottom, top) => xFloor(m, outer, box, tag, bottom, top, 2);

// [Doruk-Aksoy] A block of the lane that Scroll_Floor makes carry things east at `speed` thirty-seconds of a unit a tic, its line in a room of its own.
function carrier(m, outer, [x0, y0, x1, y1], tag, speed) {
  m.block(x0, y0, x1, y1, { ...LANE, id: tag }, outer);
  m.room(2000, 2000, 2064, 2064, LANE, (edge) => (edge === "south"
    ? { side: { texturemiddle: "STARTAN2" }, line: { special: SPECIAL.Scroll_Floor, arg0: tag, arg1: 0, arg2: 1, arg3: 128 + speed, arg4: 128 } }
    : { side: { texturemiddle: "STARTAN2" } }));
}

// [Doruk-Aksoy] Polyobject 1, an 8 by 128 wall walked so each face points out, from a room of its own to (x, y).
function polyWall(m, x, y) {
  const tpl = m.room(2000, 0, 2256, 256, LANE, () => ({ side: { texturemiddle: "STARTAN2" } }));
  const side = { texturemiddle: "BIGDOOR1" };
  m.wall(2124, 64, 2132, 64, tpl, side, { special: SPECIAL.Polyobj_StartLine, arg0: 1 });
  m.wall(2132, 64, 2132, 192, tpl, side);
  m.wall(2132, 192, 2124, 192, tpl, side);
  m.wall(2124, 192, 2124, 64, tpl, side);
  m.thing({ x: 2128, y: 128, angle: 1, type: ENGINE_THING.PolyAnchor });
  m.thing({ x, y, angle: 1, type: ENGINE_THING.PolySpawn });
}

// [Doruk-Aksoy] A 1024x512 lane, split at x 512 by a two-sided line that removes the marker when a missile crosses it on the maps that say so.
export function buildMap(map) {
  const spec = MAPS[map];
  const m = new UdmfMap();
  const props = { heightfloor: 0, heightceiling: 128, texturefloor: "FLOOR4_8", textureceiling: spec.sky ? "F_SKY1" : "CEIL3_5", lightlevel: 192 };
  const wall = { texturemiddle: "STARTAN2" };
  const west = m.sector(props), east = m.sector(props);
  m.wall(0, 0, 0, 512, west, wall);
  m.wall(0, 512, 512, 512, west, wall);
  m.wall(512, 0, 0, 0, west, wall);
  m.wall(512, 512, 1024, 512, east, wall);
  m.wall(1024, 512, 1024, 0, east, wall);
  m.wall(1024, 0, 512, 0, east, wall);
  m.opening(512, 512, 512, 0, west, east, {}, {}, spec.line ? { special: SPECIAL.Thing_Remove, arg0: MARKER_TID, missilecross: true, repeatspecial: true } : {});
  m.thing({ x: 64, y: 64, angle: 0, type: 1 });
  addPlayerStarts(m, [[64, 448], [256, 448]]);
  for (const [type, x, y, extra = {}] of spec.things) m.thing({ x, y, angle: 0, type, ...extra });
  spec.build?.(m, west, east);
  return m;
}

export const buildPk3 = (maps = Object.keys(MAPS)) => pk3([
  ...maps.map((map) => ({ name: `maps/${map}.wad`, data: wad(mapLumps(map, buildMap(map), MAPS[map].behavior ? { behavior: acsScripts(MAPS[map].behavior.scripts || SCRIPTS, MAPS[map].behavior.strings || SCRIPT_STRINGS) } : {})) })),
  { name: "decorate.txt", data: DECORATE },
  { name: "gldefs.txt", data: GLDEFS },
  { name: "sndinfo.txt", data: `${NOISE} ZXFXNOIS\n$limit ${NOISE} 0\n` },
  { name: "sounds/zxfxnois.lmp", data: dmxSound(22050) },
  { name: "mapinfo.txt", data: maps.map((map) => `map ${map} "${MAPS[map].title}"\n{\n}\n`).join("") },
]);

// [Doruk-Aksoy] `fua_dev_effects list` read: the header's adopted count, each class's verdict, the classes in the order listed, and each effect's row.
export function parseEffects(text) {
  const s = String(text);
  const head = /effects: (\d+) live, (\d+) peak, (\d+) adopted/.exec(s);
  const judged = [...s.matchAll(/^\s+(\w+): (effect|actor), \d+ adopted(?:, (\d+) live)?/gm)];
  const live = Object.fromEntries(judged.map((m) => [m[1], Number(m[3] ?? 0)]));
  const verdicts = Object.fromEntries(judged.map((m) => [m[1], m[2]]));
  const rows = [...s.matchAll(/^fxrow (\w+) (record|actor) (-?[\d.]+) (-?[\d.]+) (-?[\d.]+) (\S+)/gm)]
    .map((m) => ({ cls: m[1], kind: m[2], x: Number(m[3]), y: Number(m[4]), z: Number(m[5]), frame: m[6] }));
  return { listed: !!head, adopted: head ? Number(head[3]) : 0, live, verdicts, judged: judged.map((m) => m[1]), rows };
}

const within = (v, [lo, hi]) => v >= lo && v <= hi;
// [Doruk-Aksoy] The kind a row of `kind` "effect" takes with fua_effects on or off.
const kindFor = (kind, on) => (kind === "effect" ? (on ? "record" : "actor") : kind);

// [Doruk-Aksoy] What is wrong with one launch's effects against the map's wants.
export function effectFaults(map, got, on) {
  const spec = MAPS[map];
  const faults = [];
  if (!got.listed) return ["fua_dev_effects printed no header"];
  for (const w of spec.want) {
    const rows = got.rows.filter((r) => r.cls === w.cls);
    if (w.gone) { if (rows.length) faults.push(`${w.cls} still stands (${rows.length})`); continue; }
    if (!rows.length) { faults.push(`no ${w.cls}`); continue; }
    if (!w.some && !w.kinds && rows.length !== 1) faults.push(`${rows.length} of ${w.cls}, not 1`);
    const kinds = (w.kinds || [w.kind]).map((k) => kindFor(k, on)).sort();
    const held = rows.map((r) => r.kind).sort();
    if (w.kinds ? held.join() !== kinds.join() : held.some((k) => k !== kinds[0])) faults.push(`${w.cls} is ${held.join(", ")}, not ${kinds.join(", ")}`);
    for (const r of rows) {
      if (w.frame && r.frame !== w.frame) faults.push(`${w.cls} shows ${r.frame}, not ${w.frame}`);
      if (w.x && !within(r.x, w.x)) faults.push(`${w.cls} at x ${r.x}, not in ${w.x.join("..")}`);
      if (w.z && !within(r.z, w.z)) faults.push(`${w.cls} at z ${r.z}, not in ${w.z.join("..")}`);
    }
  }
  for (const cls of spec.refused || []) if (got.verdicts[cls] !== "actor") faults.push(`${cls} judged ${got.verdicts[cls] ?? "never"}, not refused`);
  if (on && spec.want.some((w) => w.kind === "effect" && !w.gone) && got.adopted === 0) faults.push("adopted none");
  if (!on && got.adopted !== 0) faults.push(`adopted ${got.adopted} with fua_effects 0`);
  return faults;
}

// [Doruk-Aksoy] What is wrong with MAP19's pool: full, with every steady effect left and the burst's classes sharing the loss, or empty with fua_effects 0.
export function crowdFaults(got, on) {
  const faults = [];
  const burst = BURSTS.map((cls) => got.live[cls] ?? 0);
  const steady = got.live.ZxFxSteady ?? 0;
  const total = steady + burst.reduce((a, b) => a + b, 0);
  if (steady !== (on ? STEADY : 0)) faults.push(`${steady} steady effects are left, not ${on ? STEADY : 0}`);
  if (total !== (on ? POOL_CAP : 0)) faults.push(`the pool holds ${total}, not ${on ? POOL_CAP : 0}`);
  if (Math.max(...burst) - Math.min(...burst) > 2) faults.push(`the burst's classes are left ${burst.join(", ")}`);
  return faults;
}

// [Doruk-Aksoy] Where a record and its actor part: their counts, spots within NEAR, and frames but for the `loops` classes, which two launches catch at different tics.
export function sideFaults(onRows, offRows, loops = new Set()) {
  const faults = [];
  const byClass = (rows) => rows.reduce((m, r) => m.set(r.cls, [...(m.get(r.cls) || []), r]), new Map());
  const on = byClass(onRows), off = byClass(offRows);
  for (const cls of new Set([...on.keys(), ...off.keys()])) {
    const a = on.get(cls) || [], b = off.get(cls) || [];
    if (a.length !== b.length) { faults.push(`${cls}: ${a.length} with fua_effects on, ${b.length} off`); continue; }
    const order = (rs) => [...rs].sort((p, q) => p.x - q.x || p.y - q.y || p.z - q.z);
    order(a).forEach((r, i) => {
      const s = order(b)[i];
      if (!loops.has(cls) && r.frame !== s.frame) faults.push(`${cls} shows ${r.frame} on, ${s.frame} off`);
      const d = Math.max(Math.abs(r.x - s.x), Math.abs(r.y - s.y), Math.abs(r.z - s.z));
      if (d > NEAR) faults.push(`${cls} at (${r.x}, ${r.y}, ${r.z}) on, (${s.x}, ${s.y}, ${s.z}) off`);
    });
  }
  return faults;
}

// [Doruk-Aksoy] Where game streams moved between two sim.rngdump replies, which list no client stream, against a map's `draws`: each `moved` one must have, each `held` one not.
export function drawFaults(draws, first, last) {
  const faults = [];
  const place = (dump, name) => (dump?.rngs || []).find((r) => r.c === zlib.crc32(name));
  for (const [names, want] of [[draws.moved, true], [draws.held, false]]) {
    for (const name of names) {
      const a = place(first, name), b = place(last, name);
      if (!a || !b) { faults.push(`no stream ${name}`); continue; }
      const moved = a.i !== b.i || a.u !== b.u;
      if (moved !== want) faults.push(`${name} ${moved ? "moved" : "never moved"}`);
    }
  }
  return faults;
}

// [Doruk-Aksoy] What is wrong with the listing after a restart: no header, a class listed twice, a refusal lost, or with fua_effects on no record.
export function reloadFaults(got, on) {
  if (!got.listed) return ["after a wad_reload: fua_dev_effects printed no header"];
  const faults = [...new Set(got.judged.filter((n, i) => got.judged.indexOf(n) !== i))].map((n) => `${n} listed twice`);
  for (const cls of REFUSED) if (got.verdicts[cls] !== "actor") faults.push(`${cls} judged ${got.verdicts[cls] ?? "never"}, not refused`);
  if (on && !got.rows.some((r) => r.kind === "record")) faults.push("no record");
  return faults.map((f) => `after a wad_reload: ${f}`);
}

// [Doruk-Aksoy] The map reloaded with one more file, so the set changes and the engine restarts, freeing every DECORATE class.
async function reloadAndList(c, wadPath, map) {
  const extra = path.join(os.tmpdir(), "fua-effects-reload.pk3");
  fs.writeFileSync(extra, pk3([{ name: "zxfxreload.txt", data: "a second file, so the reload changes the set\n" }]));
  await cap.exec(c, `wad_reload - ${slashed(wadPath)} ${slashed(extra)} map=${map}`, { quietMs: 600 });
  await cap.sleep(3000);
  await cap.waitInLevel(c);
  await cap.waitTics(c, 20);
  return listEffects(c);
}

// [Doruk-Aksoy] Which wanted sounds listsoundchannels lacks at their spot, within a unit; it prints a sound's map x, height, then map y.
export function soundFaults(sounds, text) {
  const playing = [...String(text).matchAll(/^(\S+) at \((-?[\d.]+), (-?[\d.]+), (-?[\d.]+)\)/gm)].map((m) => ({ name: m[1], x: Number(m[2]), y: Number(m[4]) }));
  const faults = [];
  for (const w of sounds) {
    const copies = playing.filter((p) => p.name === w.name);
    if (!copies.length) faults.push(`plays no ${w.name}`);
    else if (!copies.some((p) => Math.abs(p.x - w.x) <= 1 && Math.abs(p.y - w.y) <= 1))
      faults.push(`${w.name} plays at ${copies.map((p) => `(${p.x}, ${p.y})`).join(", ")}, not (${w.x}, ${w.y})`);
  }
  return faults;
}

const rngDump = async (c) => { const r = await c.rpc("sim.rngdump", {}); return r.result || r; };
const listEffects = async (c) => parseEffects(await cap.exec(c, "fua_dev_effects list", { quietMs: 400 }));
const stands = async (c, cls) => ((await c.rpc("world.actors", { limit: 100000, all: true }))?.actors || []).some((a) => a.c === cls);
const onRows = new Map();

// [Doruk-Aksoy] The sides: fua_effects on, then off, set from the command line since adoption starts at the first tic.
export const SIDES = [{ name: "on", launchCvars: { ...MUTE, fua_effects: 1 } }, { name: "off", launchCvars: { ...MUTE, fua_effects: 0 } }];

export async function judgeLaunch(c, inst, label, { side, wadPath }) {
  const map = label.split(" ")[0];
  // [Doruk-Aksoy] By its cvar, since a pass on another API renames the side.
  const on = side.launchCvars.fua_effects === 1;
  const first = MAPS[map].draws ? await rngDump(c) : null;
  await cap.waitTics(c, HOLD_TICS);
  // [Doruk-Aksoy] MAP19 by its counts alone, not sixteen thousand rows.
  const got = MAPS[map].crowd ? parseEffects(await cap.exec(c, "fua_dev_effects", { quietMs: 400 })) : await listEffects(c);
  const faults = effectFaults(map, got, on);
  if (MAPS[map].crowd) faults.push(...crowdFaults(got, on));
  if (first) faults.push(...drawFaults(MAPS[map].draws, first, await rngDump(c)));
  if (MAPS[map].sounds) faults.push(...soundFaults(MAPS[map].sounds, await cap.exec(c, "listsoundchannels", { quietMs: 300 })));
  if (MAPS[map].reload) faults.push(...reloadFaults(await reloadAndList(c, wadPath, map), on));
  if (MAPS[map].marker !== undefined && (await stands(c, "ZxFxMarker")) !== MAPS[map].marker) faults.push(MAPS[map].marker ? "the line removed the marker" : "the line left the marker");
  // [Doruk-Aksoy] Plain actors, which the listing leaves out.
  for (const cls of MAPS[map].stands || []) if (!(await stands(c, cls))) faults.push(`no ${cls}`);
  // [Doruk-Aksoy] MAP08's puffs come and go by the second and MAP09's drifts by its own draws, so only their own wants judge them.
  if (on) onRows.set(map, got.rows);
  else if (onRows.has(map) && !MAPS[map].apart) faults.push(...sideFaults(onRows.get(map), got.rows, new Set(MAPS[map].want.filter((w) => w.loops).map((w) => w.cls))));
  return result(label, faults, on ? "every effect did as its actor does, from the pool, and drew from its stream" : "every effect did as its record does, as an actor, and drew from its stream");
}

// [Doruk-Aksoy] The server adopts nothing and lists no effect; every client holds its own puffs as records.
export async function judgeNetplay(set, label) {
  await cap.waitTics(set.server.c, 120);
  const faults = [];
  const server = await listEffects(set.server.c);
  if (!server.listed) faults.push("the server printed no header");
  if (server.adopted !== 0 || server.rows.length) faults.push(`the server adopted ${server.adopted} and holds ${server.rows.length} effects`);
  for (const m of set.clients) {
    const got = await listEffects(m.c);
    if (!got.rows.some((r) => r.cls === "ZxFxNetPuff" && r.kind === "record")) faults.push(`the ${m.role} holds no ZxFxNetPuff record (${got.rows.map((r) => `${r.cls} ${r.kind}`).join(", ") || "none"})`);
  }
  return result(label, faults, "the server holds no effect, every client its own puffs in the pool");
}

export const CONFIGS = [{ name: "snap", players: 1, observers: 1, serverCvars: SNAP_SERVER_CVARS, maps: ["MAP08"] }];

runScenarioIfMain(import.meta.url, () => ({ name: "effects", wad: buildPk3(), maps: Object.keys(MAPS), sides: SIDES, configs: CONFIGS, judgeLaunch, judgeNetplay }),
  compareOfflineAndOnline);
