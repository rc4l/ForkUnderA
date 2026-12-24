// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Doruk-Aksoy

// [Doruk-Aksoy] features/decorate-methods: UZDoom's Actor methods called from DECORATE, each check judged in ours offline and online and in UZDoom.

import fs from "node:fs";
import path from "node:path";
import { UdmfMap, wad, mapLumps, pk3 } from "../src/udmf.mjs";
import { runScenarioIfMain, compareOfflineAndOnline, isMain } from "../src/template.mjs";
import { runUzdoom } from "../src/uzdoom.mjs";
import * as cap from "../src/capture.mjs";
import { SNAP_SERVER_CVARS } from "../src/netplay.mjs";
import { actorDef, dummy, spawn, jumpIf, all, markerState, checksDecorate, judgeMarkers, judgeLogVerdicts, verdictLine } from "../src/decoratechecks.mjs";
import { acsScripts, PCD, SCRIPT } from "../src/acs.mjs";
import { tempDir } from "../src/tempdir.mjs";

// [Doruk-Aksoy] GetLevelInfo's index of the secrets found (p_acs.h).
const LEVELINFO_FOUND_SECRETS = 4;

const ROOM = { heightfloor: 0, heightceiling: 256, texturefloor: "FLOOR4_8", textureceiling: "CEIL3_5", lightlevel: 192 };
export const ROOM_SIZE = 3072, SPACING = 256, FIRST_NUM = 32000;

// [Doruk-Aksoy] A dummy at an offset that becomes self's target, master and tracer.
const pointAt = (cls, x, y, z) => spawn(cls, x, y, z, "SXF_NOCHECKPOSITION|SXF_ISTARGET|SXF_ISMASTER|SXF_ISTRACER");
const token = (name, props = []) => actorDef(`${name} : Inventory`, ["Inventory.MaxAmount 5", ...props]);
const MONSTER = ["+ISMONSTER", "+SHOOTABLE", "+NOGRAVITY", "Health 100", "Radius 16", "Height 56"];

// [Doruk-Aksoy] The weapon check's gun: its Ready state judges FindInventory and GetPointer with the player as self, then idles.
const GUN = actorDef("ZxMGun : Weapon", ["Weapon.SelectionOrder 1", "+WEAPON.NOAUTOFIRE"], ["TNT1 A -1", "Stop",
  "Ready:", 'TNT1 A 1 A_JumpIf(FindInventory("ZxMGun") && GetPointer(AAPTR_DEFAULT) == GetPointer(AAPTR_PLAYER1) && Player && GetMaxHealth == 100 && GetMorphTics() == 0, "Good")',
  'TNT1 A 0 A_Log("zxcheck weapon fail")', spawn("ZxFail_weapon", 0, 0, 0), "Goto Idle",
  "Good:", 'TNT1 A 0 A_Log("zxcheck weapon pass")', spawn("ZxPass_weapon", 0, 0, 0),
  "Idle:", "TNT1 A 1 A_WeaponReady", "Loop", "Select:", "TNT1 A 1 A_Raise", "Loop", "Deselect:", "TNT1 A 1 A_Lower", "Loop", "Fire:", "TNT1 A 1", "Goto Idle"]);
const near = (expr, want, eps = 0.001) => `abs((${expr}) - (${want})) < ${eps}`;
// [Doruk-Aksoy] A morphed monster whose beast judges its own morph: tics left (350 and up to 255 more at random), its style and exit flash.
const BEAST = actorDef("ZxMBeast : MorphedMonster", ["-SOLID", "-COUNTKILL", "Radius 8", "Height 16"], ["TNT1 A 1",
  jumpIf(all("GetMorphTics() > 0", "GetMorphTics() <= 605", "GetMorphStyle() == MRF_FULLHEALTH", 'GetMorphExitFlash() == "TeleportFog"')), "Goto Failed",
  "Passed:", ...markerState("Pass", "morphed"), "Failed:", ...markerState("Fail", "morphed")]);
const GEM = token("ZxMGem");
// [Doruk-Aksoy] A pickup whose chain changes player 1's inventory and health by methods, self being the player, for the server to send its client.
const KIT = actorDef("ZxMKit : CustomInventory", [], ["TNT1 A -1", "Stop", "Pickup:", 'TNT1 A 0 GiveInventory("ZxMGem", 3)', 'TNT1 A 0 TakeInventory("ZxMGem", 1, true)',
  'TNT1 A 0 SetInventory("ZxMOrb", 9, true)', 'TNT1 A 0 SetInventory("ZxMDust", 2)', 'TNT1 A 0 SetInventory("ZxMDust", 0)', 'TNT1 A 0 GiveAmmo("Shell", 7)',
  'TNT1 A 0 SetAmmoCapacity("Shell", 80)', 'TNT1 A 0 GiveInventoryType("ZxMRune")', "TNT1 A 0 A_SetHealth(40)",
  'TNT1 A 0 { if (GiveBody(30) && health == 70) { GiveInventory("ZxMBodyOk", 1); } }', 'TNT1 A 0 GiveInventory("ZxMKitMark", 1)', "Stop"])
  + ["ZxMOrb", "ZxMDust", "ZxMRune", "ZxMBodyOk", "ZxMKitMark"].map((n) => token(n)).join("");
// [Doruk-Aksoy] What player 1's own client holds once the kit ran, as printinv lists it.
export const KIT_HOLDS = [["ZxMGem", "2/5"], ["ZxMOrb", "5/5"], ["Shell", "7/80"], ["ZxMRune", "1/5"], ["ZxMBodyOk", "1/5"]];
const GIVER =["actor ZxMGiver : CustomInventory", "{", "\tStates", "\t{", "\tPickup:", '\t\tTNT1 A 0 A_GiveInventory("ZxMGun")', '\t\tTNT1 A 0 A_SelectWeapon("ZxMGun")', "\t\tStop", "\t}", "}"].join("\n") + "\n";

// [Doruk-Aksoy] PR 4's world.actors flag bits, and the actors its morph and Destroy checks use.
export const MF = { SHOOTABLE: 0x4, CORPSE: 0x100000, COUNTKILL: 0x400000 };
const DOOMED = actorDef("ZxMDoomed", ["+NOGRAVITY", "+NOINTERACTION"], ["TNT1 A 1", "TNT1 A 0 Destroy", ...markerState("Fail", "destroy")]);
const MORPHED = ["+ISMONSTER", "-COUNTKILL", "Health 100", "Radius 8", "Height 16"];
// [Doruk-Aksoy] A beast that leaves by `undo` with its exit flash set to one spawning the check's pass marker, waiting past map time 0, where SetMorphTics(0) means never.
const beastLeaving = (id, cls, undo) => actorDef(`ZxMFlash_${id}`, ["+NOGRAVITY", "+NOINTERACTION"], ["TNT1 A 1", ...markerState("Pass", id)])
  + actorDef(`${cls} : MorphedMonster`, ["-SOLID", "-COUNTKILL", "Radius 8", "Height 16"],
    ["TNT1 A 2", `TNT1 A 0 SetMorphExitFlash("ZxMFlash_${id}")`, ...undo, ...markerState("Fail", id)]);
// [Doruk-Aksoy] A monster that morphs once into cls, then rests whatever state its unmorphing leaves it in.
const morphsOnce = (cls) => ['TNT1 A 0 A_JumpIf(user_n == 1, "ZxMRest")', "TNT1 A 0 { user_n = 1; }", `TNT1 A 0 A_Morph("${cls}", 350, 0, "", "TeleportFog")`,
  "ZxMRest:", "TNT1 A -1", "Stop"];

// [Doruk-Aksoy] The states a check waits in until player 1 is in, so a server runs what follows with a client watching.
const AFTER_PLAYER = ["ZxMWait:", 'TNT1 A 5 A_JumpIf(GetPointer(AAPTR_PLAYER1), "ZxMGo")', "Loop", "ZxMGo:"];
// [Doruk-Aksoy] PR 5's missiles, kept from hitting anything so each world still holds them when judged.
const BOLTS = ["A", "B", "C"].map((n) => actorDef(`ZxMBolt${n}`, ["Projectile", "+NOINTERACTION", "Speed 1"])).join("");
// [Doruk-Aksoy] Hexen's dirt lands and goes within a few tics, so these stand in for it where SpawnDirt's replacement spawns them.
const DIRT = [1, 2, 3, 4, 5, 6].map((n) => actorDef(`ZxMDirt${n} replaces Dirt${n}`, ["+NOGRAVITY", "+NOINTERACTION"])).join("");
// [Doruk-Aksoy] Client-side things the map places by a check, which each machine spawns for itself, a snapshot mirror running no method.
const CLIENT_THINGS = { sparker: { cls: "ZxMSparker", num: FIRST_NUM + 500 }, spawner: { cls: "ZxMLocalSpawner", num: FIRST_NUM + 501 } };
const CLIENT_PROPS = ["+CLIENTSIDE", "+NOGRAVITY", "+NOINTERACTION"];
// [Doruk-Aksoy] Sparking every tic, so the sparks are there when judged.
const SPARKER = actorDef(CLIENT_THINGS.sparker.cls, CLIENT_PROPS, ["TNT1 A 1 DrawSplash(4, 0, 1)", "Loop"], CLIENT_THINGS.sparker.num);
const LOCAL_SPAWNER = dummy("ZxMLocal", ["+CLIENTSIDE"])
  + actorDef(CLIENT_THINGS.spawner.cls, CLIENT_PROPS, ["TNT1 A 1", 'TNT1 A 0 SpawnClientSide("ZxMLocal")', "TNT1 A -1", "Stop"], CLIENT_THINGS.spawner.num);
// [Doruk-Aksoy] Doom's water has no splash in either engine's TERRAIN, so the splash check's pool is given the shared Water terrain.
const TERRAIN = "floor FWATER1 Water\n";
// [Doruk-Aksoy] The map's named script ACS_ScriptCall runs: the secrets found plus its argument.
export const SECRETS_SCRIPT = { name: "ZxMSecrets", type: SCRIPT.CLOSED, args: 1,
  code: [PCD.PUSHNUMBER, LEVELINFO_FOUND_SECRETS, PCD.GETLEVELINFO, PCD.PUSHSCRIPTVAR, 0, PCD.ADD, PCD.SETRESULTVALUE, PCD.TERMINATE] };

// [Doruk-Aksoy] Every method that loads and does nothing, called with what its parameters with no default need.
export const NOOP_CALLS = ["PlayActiveSound", "PlayPushSound", "PlayBounceSound(true)", "Howl",
  'S_StartSound("weapons/pistol", CHAN_BODY)', 'S_Sound("weapons/pistol", CHAN_BODY)', 'MarkSound("weapons/pistol")', 'S_ChangeMusic("D_RUNNIN")',
  "SetMusicVolume(1)", 'StartSoundSequence("DoorNormal", 0)', "StartSoundSequenceID(0, 0, 0)", "StopSoundSequence", "S_PauseSound(false, false)",
  "S_ResumeSound(false)", "NewChaseDir", "RandomChaseDir", "MonsterMove", "TryWalk", "FaceMovementDirection", "LookForEnemies(true)", "LookForMonsters",
  "LookForPlayers(true)", "LookForTid(true)", "Vec2Angle(1, 0)", "Vec2Offset(1, 1)", "Vec2OffsetZ(1, 1, 1)", "Vec3Angle(1, 0)", "Vec3Offset(1, 1, 1)",
  "AngleToVector(0)", "G_PickDeathmatchStart", "G_PickPlayerStart(0)", "GetFriction", "Tick", "BeginPlay", "PostBeginPlay", "OnDestroy", "OnLoad",
  "Travelled", "PreTravelled", "AddToTravellingList", "ChangeStatNum(100)", "ShouldSpawn", "MarkPrecacheSounds", "HandleSpawnFlags", "RemoveFromHash",
  "CheckPortalTransition", "FallAndSink(1, 0)", "Grind(false)", "MorphedDeath", "OnGiveSecret(false, false)", "PlayDiveOrSurfaceSounds(0)",
  "ClearInterpolation", "ClearFOVInterpolation", "EnableNetworking(true)", "ValidateNameIndex(0)", 'FindClass("Actor")', 'FindFunction("Actor", "Tick")',
  "GetDropItems", "GetFloorTerrain", "GetNetworkID", "GetPhysicsTimeStep", "FindUniqueTid", 'C_MidPrint("SmallFont", "Zx")', "MSTime", "MSTimeF",
  "PlayerTeleportedMakeRumble", "PlayerUsedSomethingMakeRumble(0, 0, 0, 0)"];

export const CHECKS = [
  { id: "getpointer", what: "GetPointer", defs: dummy("ZxMDummy"),
    states: [pointAt("ZxMDummy", 64, 0, 0), jumpIf(all("GetPointer(AAPTR_TARGET)", "GetPointer(AAPTR_TARGET) == GetPointer(AAPTR_MASTER)", "!GetPointer(AAPTR_NULL)",
      "GetPointer(AAPTR_DEFAULT) != GetPointer(AAPTR_TARGET)"))] },
  { id: "pointerfields", what: "target, master, tracer and the other pointer fields",
    states: [pointAt("ZxMDummy", 64, 0, 0), jumpIf(all("target", "target == master", "tracer == GetPointer(AAPTR_TRACER)", "!lastenemy", "!goal", "!Poisoner",
      "!DamageSource", "!Inv", "!Player", "!BlockingMobj", "CurSector", "floorsector == CurSector"))] },
  { id: "findinventory", what: "FindInventory, a class given as a word, and Inv", defs: token("ZxMToken") + token("ZxMToken2"),
    states: ['TNT1 A 0 A_GiveInventory("ZxMToken", 2)', jumpIf(all('FindInventory("ZxMToken")', "FindInventory(ZxMToken) == Inv", '!FindInventory("ZxMToken2")',
      '!FindInventory("Inventory")', 'FindInventory("Inventory", true) == Inv'))] },
  { id: "firstinv", what: "FirstInv, with and without parentheses", defs: token("ZxMBarItem", ["+INVENTORY.INVBAR"]) + token("ZxMPlainItem"),
    states: ['TNT1 A 0 A_GiveInventory("ZxMBarItem")', 'TNT1 A 0 A_GiveInventory("ZxMPlainItem")',
      jumpIf(all('FirstInv() == FindInventory("ZxMBarItem")', "FirstInv == FirstInv()", 'Inv == FindInventory("ZxMPlainItem")'))] },
  { id: "findstate", what: "FindState, FindStateByString, and states compared",
    states: [jumpIf(all('FindState("ZxMLabel")', '!FindState("ZxMNoSuch")', 'FindStateByString("ZxMLabel") == FindState("ZxMLabel")',
      'FindState("ZxMLabel.Sub") == FindState("ZxMLabel")', '!FindState("ZxMLabel.Sub", true)', 'FindState("Spawn") != FindState("ZxMLabel")')),
    "Goto Failed", "ZxMLabel:", "TNT1 A 0", "Goto Failed"] },
  // [Doruk-Aksoy] A seeker finds what it may attack, its target the friend it spares; UZDoom's frontline keeps what is behind an east-facing searcher.
  { id: "rough", what: "RoughMonsterSearch with frontonly and fov, and AimTarget", props: ["+SEEKERMISSILE", "Radius 16", "Height 56"],
    defs: actorDef("ZxMMonster", MONSTER),
    states: [spawn("ZxMDummy", -64, 0, 0, "SXF_NOCHECKPOSITION|SXF_ISTARGET"), spawn("ZxMMonster", 96, 0, 0, "SXF_NOCHECKPOSITION|SXF_ISTRACER"),
      jumpIf(all("tracer", "RoughMonsterSearch(1) == tracer", "RoughMonsterSearch(1, false, false, 30) == tracer", "!RoughMonsterSearch(1, false, true)",
        "AimTarget() == tracer"))] },
  { id: "frame", what: "methods as a frame's action, a state given back being jumped to",
    states: [pointAt("ZxMDummy", 64, 0, 0), "TNT1 A 0 GetPointer(AAPTR_TARGET)", "TNT1 A 0 FirstInv", 'TNT1 A 0 FindState("Passed")', "Goto Failed"] },
  { id: "block", what: "methods in a { } block", vars: ["var int user_n;"],
    states: [pointAt("ZxMDummy", 64, 0, 0), 'TNT1 A 0 { if (GetPointer(AAPTR_TARGET) == target) { user_n = 1; } if (FindInventory("ZxMToken2")) { user_n = 2; } }',
      jumpIf("user_n == 1")] },
  { id: "weapon", what: "FindInventory and GetPointer in a weapon's states, self being its player", defs: GUN + GIVER, verdictBy: true,
    // [Doruk-Aksoy] A netgame's player joins after the map starts and is respawned as it does, so the gun is given again while player 1 lacks it.
    states: ["ZxMWait:", 'TNT1 A 5 A_JumpIf(GetPointer(AAPTR_PLAYER1) && !CountInv("ZxMGun", AAPTR_PLAYER1), "ZxMGive")', "Loop",
      "ZxMGive:", 'TNT1 A 0 A_GiveInventory("ZxMGiver", 1, AAPTR_PLAYER1)', "Goto ZxMWait"] },
  // [Doruk-Aksoy] PR 2's queries, each check reading what UZDoom gave for the same actor.
  { id: "health", what: "SpawnHealth and GetMaxHealth", props: ["Health 80"], states: [jumpIf(all("SpawnHealth() == 80", "GetMaxHealth == 80", "GetMaxHealth(true) == 80"))] },
  { id: "heights", what: "GetCameraHeight and GetDeathHeight, given and not", props: ["Height 56", "CameraHeight 40", "DeathHeight 20"],
    states: [jumpIf(all("GetCameraHeight() == 40", "GetDeathHeight() == 20", "!GetBobOffset", "GetBobOffset(0.5) == 0"))] },
  { id: "heights0", what: "GetCameraHeight and GetDeathHeight from the height", props: ["Height 56"], states: [jumpIf(all("GetCameraHeight() == 28", "GetDeathHeight() == 14", "CameraHeight < -2000000000"))] },
  { id: "bob", what: "GetBobOffset of a floating actor", props: ["+FLOATBOB"], states: [jumpIf(all("GetBobOffset >= -8", "GetBobOffset <= 8", "GetBobOffset(0.5) != GetBobOffset"))] },
  { id: "looks", what: "GetRenderStyle, GetCharacterName, GetDecalName, HasConversation and CanTalk", props: ["RenderStyle Add", 'Tag "Zx Probe"', "Decal BulletChip"],
    states: [jumpIf(all("GetRenderStyle() == STYLE_Add", 'GetCharacterName() == "Zx Probe"', 'GetDecalName() == "BulletChip"', "!HasConversation()", "!CanTalk()"))] },
  // [Doruk-Aksoy] UZDoom compares a class with text only for classes it knew before the pk3, so mod classes are compared with another call's class.
  { id: "classes", what: "GetReplacement, GetReplacee, GetSpawnableType, GetSpriteIndex and the armor classes",
    defs: actorDef("ZxMOld") + actorDef("ZxMNew replaces ZxMOld") + actorDef("ZxMSpawnable", ["SpawnID 250"]),
    states: [jumpIf(all('GetReplacement("ZxMOld") == GetReplacement("ZxMNew")', 'GetReplacement("ZxMOld") != GetReplacement("Clip")', 'GetReplacement("Clip") == "Clip"',
      'GetReplacee("ZxMNew") == GetReplacee("ZxMOld")', 'GetReplacee("ZxMNew") != GetReplacee("Clip")', 'GetSpawnableType(250) == GetReplacement("ZxMSpawnable")',
      'GetSpriteIndex("TROO") >= 0', 'GetSpriteIndex("ZXQQ") == -1', 'GetBasicArmorClass() == "BasicArmor"', 'GetHexenArmorClass() == "HexenArmor"',
      'GetAmmoCapacity("Clip") == 200'))] },
  { id: "blood", what: "GetBloodType", props: ["BloodType ZxMBlood"], defs: actorDef("ZxMBlood : Blood"),
    states: [jumpIf(all('GetBloodType(0) == GetReplacement("ZxMBlood")', "GetBloodType(1) == GetBloodType(0)", "!GetBloodType(3)"))] },
  { id: "unmorphed", what: "GetMorphStyle, GetMorphTics and GetMorphExitFlash of an actor never morphed",
    states: [jumpIf(all("GetMorphStyle() == 0", "GetMorphTics() == 0", "!GetMorphExitFlash()"))] },
  { id: "morphed", what: "GetMorphStyle, GetMorphTics and GetMorphExitFlash of a morphed monster", verdictBy: true, defs: BEAST,
    props: ["+ISMONSTER", "-COUNTKILL", "Health 100", "Radius 8", "Height 16"],
    states: ['TNT1 A 0 A_Morph("ZxMBeast", 350, MRF_FULLHEALTH, "", "TeleportFog")', "TNT1 A -1", "Stop"] },
  { id: "damage", what: "ApplyDamageFactor, ApplyDamageFactors, GetModifiedDamage and IsZeroDamage", props: ["DamageFactor 2", 'DamageFactor "Fire", 0.5'],
    defs: actorDef("ZxMProt : PowerProtection", ['DamageFactor "Fire", 0.5', "Powerup.Duration 1000"]),
    states: ['TNT1 A 0 A_GiveInventory("ZxMProt")', jumpIf(all('ApplyDamageFactor("Fire", 10) == 10', 'ApplyDamageFactor("Ice", 10) == 20',
      'ApplyDamageFactors("ZxMProt", "Fire", 10, 40) == 5', 'ApplyDamageFactors("Clip", "Fire", 10, 40) == 40', 'GetModifiedDamage("Fire", 10, true) == 5',
      'GetModifiedDamage("Fire", 10, false) == 10', "IsZeroDamage()"))] },
  { id: "math", what: "PitchFromVel, Tics2Seconds, BAM and GameType", states: ["TNT1 A 0 A_ChangeVelocity(1, 0, -1)",
    jumpIf(all(near("PitchFromVel()", 45), "Tics2Seconds(70) == 2", "Tics2Seconds(34) == 0", "BAM(90) == 1073741824", "BAM(-90) == -1073741824", "GameType() == 1"))] },
  { id: "skill", what: "G_SkillName, G_SkillPropertyInt and G_SkillPropertyFloat",
    states: [jumpIf(all('G_SkillName() != ""', "G_SkillPropertyInt(SKILLP_ACSReturn) == 2", "G_SkillPropertyInt(SKILLP_FastMonsters) == 0",
      "G_SkillPropertyFloat(SKILLP_DamageFactor) == 1", "G_SkillPropertyFloat(SKILLP_AmmoFactor) == 1"))] },
  { id: "position", what: "CheckMeleeRange2, CheckNoDelay, TestMobjLocation, TestMobjZ, HitFriend, CanRaise and IsClientSide",
    states: [spawn("ZxMDummy", 100, 0, 0, "SXF_NOCHECKPOSITION|SXF_ISTARGET"),
      jumpIf(all("CheckMeleeRange2()", "CheckNoDelay()", "TestMobjLocation()", "TestMobjZ", "!HitFriend()", "!CanRaise", "!IsClientSide()"))] },
  // [Doruk-Aksoy] Ours only: UZDoom records a thinker's list only when ChangeStatNum moves it, so a spawned actor reads -1 there.
  { id: "statnum", what: "GetStatNum", fua: true, states: [jumpIf("GetStatNum() == 100")] },
  // [Doruk-Aksoy] Offline only: a dedicated server loads no sound, so it reads 0 and nothing playing; UZDoom gives this lump half its 0.5 seconds, so only some length is asked.
  { id: "sound", what: "S_GetLength and IsActorPlayingSound", online: false, states: ['TNT1 A 0 A_PlaySound("weapons/pistol", CHAN_WEAPON)',
    jumpIf(all('S_GetLength("weapons/pistol") > 0', "!IsActorPlayingSound(CHAN_BODY)",
      '!IsActorPlayingSound(CHAN_WEAPON, "weapons/shotgf")'))] },
  // [Doruk-Aksoy] PR 3's inventory methods on the check's own actor, each call's result and what it left; the kit check below defines ZxMRune, so its class is named before DECORATE reaches it.
  { id: "give", what: "GiveInventory, the give cheat and GiveInventoryType", defs: GEM,
    states: ['TNT1 A 0 GiveInventory("ZxMGem", 3)', jumpIf(all('CountInv("ZxMGem") == 3', 'GiveInventory("ZxMGem", 9, true)', 'CountInv("ZxMGem") == 5',
      '!GiveInventory("ZxMGem", 1)', 'GiveInventoryType("ZxMRune") == FindInventory("ZxMRune")', 'CountInv("ZxMRune") == 1'))] },
  { id: "take", what: "TakeInventory, from DECORATE and not", states: ['TNT1 A 0 GiveInventory("ZxMGem", 5)',
    jumpIf(all('!TakeInventory("ZxMGem", 2)', 'CountInv("ZxMGem") == 3', 'TakeInventory("ZxMGem", -1, true)', 'CountInv("ZxMGem") == 2',
      'TakeInventory("ZxMGem", 0, true)', '!FindInventory("ZxMGem")', '!TakeInventory("ZxMGem", 1, true)'))] },
  { id: "set", what: "SetInventory up, down, past the maximum and to nothing",
    states: [jumpIf(all('SetInventory("ZxMGem", 4)', 'CountInv("ZxMGem") == 4', '!SetInventory("ZxMGem", 4)', 'SetInventory("ZxMGem", 9)', 'CountInv("ZxMGem") == 5',
      'SetInventory("ZxMGem", 9, true)', 'CountInv("ZxMGem") == 9', 'SetInventory("ZxMGem", 2)', 'CountInv("ZxMGem") == 2', 'SetInventory("ZxMGem", 0)',
      '!FindInventory("ZxMGem")', 'SetInventory("ZxMGem", 0)'))] },
  { id: "ammo", what: "GiveAmmo and SetAmmoCapacity, held and not",
    states: ['TNT1 A 0 SetAmmoCapacity("Cell", 444)', jumpIf(all('GiveAmmo("Shell", 7)', 'CountInv("Shell") == 7', 'GetAmmoCapacity("Cell") == 444', 'FindInventory("Cell")',
      'CountInv("Cell") == 0'))] },
  { id: "clear", what: "ClearInventory, an undroppable item kept", defs: token("ZxMKeep", ["+INVENTORY.UNDROPPABLE"]),
    states: ['TNT1 A 0 GiveInventory("ZxMGem", 2)', 'TNT1 A 0 GiveInventory("ZxMKeep", 1)', "TNT1 A 0 ClearInventory", jumpIf(all('!FindInventory("ZxMGem")', 'CountInv("ZxMKeep") == 1'))] },
  { id: "body", what: "GiveBody up to the spawn health, a monster's max ignored", props: ["Health 100"],
    states: ["TNT1 A 0 A_SetHealth(40)", jumpIf(all("GiveBody(30)", "health == 70", "GiveBody(100)", "health == 100", "!GiveBody(5)", "!GiveBody(50, 150)", "health == 100"))] },
  // [Doruk-Aksoy] UZDoom's TossItem adds its spread to what the actor already moves by.
  { id: "toss", what: "TossItem", states: ["TNT1 A 0 A_ChangeVelocity(2, 0, 0)", "TNT1 A 0 TossItem", jumpIf(all("velx >= 1", "velx <= 3", "velz >= 5", "velz < 9"))] },
  // [Doruk-Aksoy] PR 4's methods that change the actor: `row` is what the actor's world.actors row must hold, `same` the fields a client shares with the server, `bits` the only bits of one compared, `gone` classes no world may hold.
  { id: "zmove", what: "SetZ and AddZ", vars: ["var float user_f;"], states: ["TNT1 A 0 SetZ(40)", "TNT1 A 0 { AddZ(8); user_f = z; }", jumpIf("z == 48 && user_f == 48")],
    row: (r) => r.z === 48, same: ["z"] },
  // [Doruk-Aksoy] UZDoom refuses empty parentheses on a method whose parameters all have defaults, so Thrust and VelFromAngle take theirs as frames' calls.
  { id: "velocity", what: "VelFromAngle, Thrust and Vel3DFromAngle, given and with the actor's own speed and angle", props: ["Speed 3"],
    vars: ["var float user_a;", "var float user_b;", "var float user_c;", "var float user_h;", "var float user_d;", "var float user_e;", "var float user_g;"],
    states: ["TNT1 A 0 VelFromAngle(4, 90)", "TNT1 A 0 { user_a = vely; Thrust(2, 0); user_b = velx; }", "TNT1 A 0 Thrust", "TNT1 A 0 { user_c = velx; Thrust(1); user_h = velx; }",
      "TNT1 A 0 VelFromAngle", "TNT1 A 0 { user_d = velx; Vel3DFromAngle(10, 0, 90); user_e = velz; user_g = velx; A_Stop(); }",
      jumpIf(all(near("user_a", 4), near("user_b", 2), near("user_c", 5), near("user_h", 6), near("user_d", 3), near("user_e", -10), near("user_g", 0)))] },
  // [Doruk-Aksoy] A random TID, so a level-3 mirror that ran the block's ChangeTid itself would hold another than the server's.
  { id: "tid", what: "ChangeTid from a block, a mirror leaving it to the server", vars: ["var int user_n;"],
    states: ["TNT1 A 0 { user_n = random(1000, 30000); ChangeTid(user_n); }", jumpIf("tid == user_n && tid >= 1000")], row: (r) => r.tid >= 1000, same: ["tid"] },
  { id: "tag", what: "SetTag", props: ['Tag "Zx Probe"'], states: ['TNT1 A 0 SetTag("Zx Renamed")', jumpIf('GetCharacterName() == "Zx Renamed"')],
    row: (r) => r.tag === "Zx Renamed", same: ["tag"] },
  { id: "shade", what: "SetShade", states: ['TNT1 A 0 SetShade("Red")', "Goto Passed"], row: (r) => r.fill === 0xFF0000, same: ["fill"] },
  { id: "setdamage", what: "SetDamage and RestoreDamage", props: ["Damage 5"], vars: ["var int user_n;"],
    states: ["TNT1 A 0 { SetDamage(0); user_n = IsZeroDamage(); RestoreDamage(); }", jumpIf("user_n == 1 && !IsZeroDamage()")] },
  { id: "restorestyle", what: "RestoreRenderStyle", props: ["RenderStyle Add", "Alpha 0.5"],
    states: ["TNT1 A 0 A_SetRenderStyle(1, STYLE_Normal)", "TNT1 A 0 RestoreRenderStyle", jumpIf(all("GetRenderStyle() == STYLE_Add", "alpha == 0.5"))],
    row: (r) => Math.abs(r.alpha - 0.5) < 1e-6, same: ["style", "alpha"] },
  { id: "bounce", what: "ClearBounce", props: ["BounceType Doom"],
    states: ["TNT1 A 0 ClearBounce", 'TNT1 A 0 A_CheckFlag("BOUNCEONWALLS", "Failed")', 'TNT1 A 0 A_CheckFlag("BOUNCEONFLOORS", "Failed")', "Goto Passed"],
    row: (r) => r.bounce === 0, same: ["bounce"] },
  { id: "counters", what: "ClearCounters", states: ['TNT1 A 0 A_ChangeFlag("COUNTKILL", true)', "TNT1 A 0 ClearCounters", 'TNT1 A 0 A_CheckFlag("COUNTKILL", "Failed")', "Goto Passed"],
    row: (r) => (r.fl & MF.COUNTKILL) === 0, same: ["fl"], bits: { fl: MF.COUNTKILL } },
  // [Doruk-Aksoy] nofunction skips every action until the chain rests, here a jump to Failed, and the next tic goes on to Passed.
  { id: "statelabel", what: "SetStateLabel with nofunction", states: ['TNT1 A 0 SetStateLabel("ZxMNoFn", true)', "Goto Failed", "ZxMNoFn:", 'TNT1 A 1 A_Jump(256, "Failed")', "Goto Passed"] },
  { id: "idle", what: "SetIdle", states: ["TNT1 A 0 SetIdle", "Goto Failed", "Idle:", "TNT1 A 0", "Goto Passed"] },
  { id: "revive", what: "Revive after a death, its flags and health back", props: ["+SHOOTABLE", "Health 50"],
    states: ["TNT1 A 0 A_Die", "Goto Failed", "Death:", "TNT1 A 1", "TNT1 A 0 Revive", 'TNT1 A 0 A_CheckFlag("CORPSE", "Failed")', 'TNT1 A 0 A_CheckFlag("SHOOTABLE", "ZxMUp")',
      "Goto Failed", "ZxMUp:", jumpIf("health == 50")],
    row: (r) => r.health === 50 && (r.fl & MF.SHOOTABLE) !== 0 && (r.fl & MF.CORPSE) === 0, same: ["health", "fl"], bits: { fl: MF.SHOOTABLE | MF.CORPSE } },
  // [Doruk-Aksoy] UZDoom's SinkMobj adds its last step whole and stops at the height, RaiseMobj stops at 0.
  { id: "floorclip", what: "SinkMobj and RaiseMobj", props: ["Height 56"],
    vars: ["var int user_a;", "var int user_b;", "var int user_c;", "var int user_d;", "var int user_e;"],
    states: ["TNT1 A 0 { user_a = SinkMobj(20); user_b = SinkMobj(40); user_c = SinkMobj(1); user_d = RaiseMobj(50); user_e = RaiseMobj(50); }", "TNT1 A 0 SinkMobj(24)",
      jumpIf(all("user_a == 0", "user_b == 0", "user_c == 1", "user_d == 0", "user_e == 1"))], row: (r) => r.clip === 24, same: ["clip"] },
  { id: "pain", what: "TriggerPainChance, by chance and forced", props: ["PainChance 0", "+SHOOTABLE", "Health 100"], vars: ["var int user_n;"],
    states: ['TNT1 A 0 { user_n = TriggerPainChance("None"); }', 'TNT1 A 0 TriggerPainChance("None", true)', "Goto Failed", "Pain:", jumpIf("user_n == 0")] },
  { id: "unmorph", what: "SetMorphTics, SetMorphExitFlash and CheckUnmorph", verdictBy: true, props: MORPHED, vars: ["var int user_n;"],
    defs: beastLeaving("unmorph", "ZxMUnBeast", ["TNT1 A 0 SetMorphTics(0)", "TNT1 A 0 CheckUnmorph"]), states: morphsOnce("ZxMUnBeast"), gone: ["ZxMUnBeast"] },
  { id: "undomorph", what: "UndoMonsterMorph", verdictBy: true, props: MORPHED, vars: ["var int user_n;"],
    defs: beastLeaving("undomorph", "ZxMUndoBeast", ["TNT1 A 0 UndoMonsterMorph(true)"]), states: morphsOnce("ZxMUndoBeast"), gone: ["ZxMUndoBeast"] },
  // [Doruk-Aksoy] CheckBossDeath needs a living player, which a server has only once one joins.
  { id: "floorqueries", what: "FindFloorCeiling, AdjustFloorClip, CheckFakeFloorTriggers, the 3D floor hits, UpdateWaterLevel and CheckBossDeath",
    states: [...AFTER_PLAYER, "TNT1 A 0 FindFloorCeiling", "TNT1 A 0 AdjustFloorClip", "TNT1 A 0 CheckFakeFloorTriggers(0)",
      jumpIf(all("!CheckFor3DFloorHit(0, false)", "!CheckFor3DCeilingHit(256, false)", "!UpdateWaterLevel(false)", "CheckBossDeath()"))] },
  { id: "destroy", what: "Destroy", defs: DOOMED, states: [spawn("ZxMDoomed", 32, 0, 0, "SXF_NOCHECKPOSITION|SXF_ISTRACER"), "TNT1 A 5", jumpIf("!tracer")], gone: ["ZxMDoomed"] },
  // [Doruk-Aksoy] PR 5's spawns, effects and secrets: `held` lists the classes each world holds and how many ({ offline, server, client } where the sides differ),
  // [Doruk-Aksoy] `sparks` whether each side's world draws sparks near the check, and `level` what sim.tic must show.
  { id: "spawn", what: "Spawn, at the map origin", defs: dummy("ZxMSpawnee"), states: [jumpIf('Spawn("ZxMSpawnee")')],
    held: [{ cls: "ZxMSpawnee", n: 1, row: (r) => r.x === 0 && r.y === 0 }] },
  // [Doruk-Aksoy] `place` lists the client-side things the map puts at the check, whose calls are the check.
  { id: "clientside", what: "SpawnClientSide", defs: LOCAL_SPAWNER, place: [CLIENT_THINGS.spawner], states: ["Goto Passed"],
    held: [{ cls: "ZxMLocal", n: { offline: 1, server: 0, client: 1 } }] },
  { id: "missiles", what: "SpawnMissileAngle, SpawnMissileAngleZ and SpawnMissileAngleZSpeed", defs: BOLTS,
    states: [jumpIf(all('SpawnMissileAngle("ZxMBoltA", 90, 1)', 'SpawnMissileAngleZ(8, "ZxMBoltB", 180, 0)', 'SpawnMissileAngleZSpeed(16, "ZxMBoltC", 0, 0, 5)'))],
    held: [{ cls: "ZxMBoltA", n: 1, row: (r) => Math.abs(r.vy - 1) < 1e-3 && r.vz === 1 && r.angle === 90, same: ["vx", "vy", "vz", "angle"] },
      { cls: "ZxMBoltB", n: 1, row: (r) => Math.abs(r.vx + 1) < 1e-3 && r.z === 8, same: ["vx", "vy", "vz", "angle", "z"] },
      { cls: "ZxMBoltC", n: 1, row: (r) => r.vx === 5 && r.z === 16, same: ["vx", "vy", "vz", "angle", "z"] }] },
  { id: "missilespawn", what: "CheckMissileSpawn", states: [jumpIf("CheckMissileSpawn(8)")] },
  { id: "dirt", what: "SpawnDirt", defs: DIRT, states: ["TNT1 A 0 SpawnDirt(8)", "Goto Passed"], held: [{ cls: /^ZxMDirt[1-6]$/, n: 1 }] },
  { id: "splash", what: "HitFloor and CheckSplash, on water", pool: "FWATER1", states: ["TNT1 A 0 CheckSplash(8)", jumpIf("HitFloor()")] },
  { id: "effects", what: "DrawSplash and TraceBleedAngle", defs: SPARKER, place: [CLIENT_THINGS.sparker], states: ["TNT1 A 0 TraceBleedAngle(30, 0, 0)", "Goto Passed"],
    sparks: { offline: true, server: false, client: true } },
  { id: "secret", what: "GiveSecret and ACS_ScriptCall", states: ["TNT1 A 0 GiveSecret(false, false)", jumpIf('ACS_ScriptCall("ZxMSecrets", 40) == 41')],
    level: (t) => t.foundsecrets === 1 },
  // [Doruk-Aksoy] Ours only: UZDoom's do what they say, Destroy and Spawn included; ours load, run and give nothing, the actor going on.
  { id: "noops", what: "the methods that do nothing, as frames, in a block and as values", fua: true, vars: ["var int user_n;"],
    states: [...NOOP_CALLS.map((call) => `TNT1 A 0 ${call}`), "TNT1 A 0 { Howl(); user_n = 1 + MSTime(); }",
      jumpIf(all("user_n == 1", "!MonsterMove()", '!FindClass("Actor")', "GetPhysicsTimeStep() == 0", "!MorphedDeath()"))] },
  // [Doruk-Aksoy] Ours only: features/acs-handles' actor data, written through a pointer and to no actor, its keys ignoring case.
  { id: "actordata", what: "fua_SetActorData, fua_GetActorData, fua_HasActorData and fua_ClearActorData", fua: true,
    states: [pointAt("ZxMDummy", 64, 0, 0), "TNT1 A 0 fua_SetActorData(ZxMKey, 7)", "TNT1 A 0 fua_SetActorData(ZxMAim, 3, AAPTR_TARGET)",
      "TNT1 A 0 fua_SetActorData(ZxMGone, 1)", "TNT1 A 0 fua_ClearActorData(ZxMGone)", "TNT1 A 0 fua_SetActorData(ZxMKey, 9, AAPTR_NULL)",
      "TNT1 A 0 { fua_SetActorData(ZxMBlock, fua_GetActorData(ZxMKey) + 1); }",
      `TNT1 A 0 A_JumpIf(!(${all("fua_GetActorData(ZxMKey) == 7", "fua_GetActorData(zxmkey) == 7", "fua_HasActorData(ZxMKey)", "fua_GetActorData(ZxMBlock) == 8",
        "fua_GetActorData(ZxMUnset, -4) == -4", "!fua_HasActorData(ZxMUnset)", "!fua_HasActorData(ZxMGone)", "fua_GetActorData(ZxMAim, 0, AAPTR_TARGET) == 3",
        "fua_GetActorData(ZxMAim, 0, AAPTR_MASTER) == 3", "!fua_HasActorData(ZxMAim)", "fua_GetActorData(ZxMKey, -2, AAPTR_NULL) == -2",
        "!fua_HasActorData(ZxMKey, AAPTR_NULL)")}), "Failed")`,
      "TNT1 A 0 fua_ClearActorData", jumpIf(all("!fua_HasActorData(ZxMKey)", "!fua_HasActorData(ZxMBlock)", "fua_HasActorData(ZxMAim, AAPTR_TARGET)"))] },
  { id: "kit", what: "the inventory methods on a player, from a pickup's chain", defs: KIT, verdictBy: true,
    states: ["ZxMWait:", 'TNT1 A 5 A_JumpIf(GetPointer(AAPTR_PLAYER1) && !CountInv("ZxMKitMark", AAPTR_PLAYER1), "ZxMGive")', "Loop",
      "ZxMGive:", 'TNT1 A 0 A_GiveInventory("ZxMKit", 1, AAPTR_PLAYER1)',
      `TNT1 A 0 A_JumpIf(${all(...KIT_HOLDS.map(([n, held]) => `CountInv("${n}", AAPTR_PLAYER1) == ${held.split("/")[0]}`), '!CountInv("ZxMDust", AAPTR_PLAYER1)')}, "ZxMGood")`,
      ...markerState("Fail", "kit").slice(0, 2), "Goto ZxMWait", "ZxMGood:", ...markerState("Pass", "kit").slice(0, 2), "Goto ZxMWait"] },
];

const numOf = (c) => FIRST_NUM + CHECKS.indexOf(c);
// [Doruk-Aksoy] The checks UZDoom runs: those not marked as ours alone.
export const checksFor = (withFua = true) => CHECKS.filter((c) => withFua || !c.fua);
export const onlineChecks = () => CHECKS.filter((c) => c.online !== false);
export const buildDecorate = (withFua = true) => checksDecorate(checksFor(withFua), numOf);

export function checkSpot(i) {
  const perRow = Math.floor((ROOM_SIZE - SPACING) / SPACING);
  return { x: SPACING + (i % perRow) * SPACING, y: SPACING + 256 + Math.floor(i / perRow) * SPACING };
}

export function buildMap(withFua = true) {
  const m = new UdmfMap();
  const room = m.room(0, 0, ROOM_SIZE, ROOM_SIZE, ROOM, () => ({ side: { texturemiddle: "STARTAN2" } }));
  for (const [type, x] of [[1, 128], [2, 256], [3, 384], [4, 512]]) m.thing({ x, y: 64, angle: 90, type });
  CHECKS.forEach((c, i) => {
    if (!withFua && c.fua) return;
    const at = checkSpot(i);
    // [Doruk-Aksoy] A check on a pool stands in a sector floored with its flat.
    if (c.pool) m.block(at.x - 64, at.y - 64, at.x + 64, at.y + 64, { ...ROOM, texturefloor: c.pool }, room);
    m.thing({ ...at, angle: 0, type: numOf(c) });
    for (const p of c.place || []) m.thing({ ...at, angle: 0, type: p.num });
  });
  return m;
}

export const buildPk3 = (withFua = true) => pk3([{ name: "maps/MAP01.wad", data: wad(mapLumps("MAP01", buildMap(withFua), { behavior: acsScripts([SECRETS_SCRIPT]) })) },
  { name: "decorate.txt", data: buildDecorate(withFua) }, { name: "terrain.txt", data: TERRAIN }]);

// [Doruk-Aksoy] The checks finish within a few tics of the map's start, the weapon's once it is raised.
export const SETTLE_TICS = 70;

async function worldOf(c) {
  return (await c.rpc("world.actors", { limit: 100000, all: true }))?.actors || [];
}

// [Doruk-Aksoy] What is wrong with the rows of PR 4's checks in one world: a row unlike its `row`, a class it should have lost, and with a server's world given, a field unlike the server's.
export function judgeRows(actors, checks, serverActors = null) {
  const rowOf = (list, c) => list.find((a) => a.c === `ZxChk_${c.id}`);
  const faults = [];
  for (const c of checks) {
    for (const cls of c.gone || []) if (actors.some((a) => a.c === cls)) faults.push(`${c.id}: ${cls} still held`);
    if (!c.row && !c.same) continue;
    const r = rowOf(actors, c);
    if (!r) { faults.push(`${c.id}: no row`); continue; }
    if (c.row && !c.row(r)) faults.push(`${c.id}: row unlike ${c.what}${(c.same || []).map((k) => ` (${k} ${r[k]})`).join("")}`);
    const s = serverActors && rowOf(serverActors, c);
    if (!serverActors || !c.same) continue;
    const part = (row, k) => (c.bits && c.bits[k] !== undefined ? row[k] & c.bits[k] : row[k]);
    const differ = s ? c.same.filter((k) => part(s, k) !== part(r, k)) : [];
    if (!s || differ.length) faults.push(`${c.id}: unlike the server's${differ.map((k) => ` (${k} ${r[k]}, server ${s[k]})`).join("")}`);
  }
  return faults;
}

// [Doruk-Aksoy] What is wrong with PR 5's spawns in one world of `side`: a `held` class held another number of times, a row unlike its `row`, and with a server's world given, a `same` field unlike the server's.
export function judgeSpawned(actors, checks, side, serverActors = null) {
  const ofClass = (list, cls) => list.filter((a) => (cls instanceof RegExp ? cls.test(a.c) : a.c === cls));
  const faults = [];
  for (const c of checks) {
    for (const h of c.held || []) {
      const rows = ofClass(actors, h.cls);
      const want = typeof h.n === "number" ? h.n : h.n[side];
      if (rows.length !== want) { faults.push(`${c.id}: ${rows.length} ${h.cls}, not ${want}`); continue; }
      for (const r of rows) if (h.row && !h.row(r)) faults.push(`${c.id}: ${r.c} unlike ${c.what}`);
      const s = serverActors && h.same ? ofClass(serverActors, h.cls)[0] : null;
      const differ = s && rows.length ? h.same.filter((k) => s[k] !== rows[0][k]) : [];
      if (differ.length) faults.push(`${c.id}: ${rows[0].c} unlike the server's${differ.map((k) => ` (${k} ${rows[0][k]}, server ${s[k]})`).join("")}`);
    }
  }
  return faults;
}

// [Doruk-Aksoy] What is wrong with PR 5's level checks in one world of `side`: sim.tic unlike a `level`, and sparks near a `sparks` check where its side draws none or the reverse.
export function judgeLevel(tic, particles, checks, side) {
  const faults = [];
  for (const c of checks) {
    if (c.level && !c.level(tic || {})) faults.push(`${c.id}: sim.tic unlike ${c.what}`);
    if (!c.sparks) continue;
    const at = checkSpot(CHECKS.indexOf(c));
    const near = particles.filter((p) => Math.hypot(p.x - at.x, p.y - at.y) < 128).length;
    if ((near > 0) !== c.sparks[side]) faults.push(`${c.id}: ${near} sparks near it, ${c.sparks[side] ? "some" : "none"} wanted`);
  }
  return faults;
}

// [Doruk-Aksoy] Every fault of one world of `side`, with the server's actors given for a client's.
async function judgeWorld(c, actors, checks, side, serverActors = null) {
  const particles = (await c.rpc("world.particles"))?.particles || [];
  return [...judgeMarkers(actors, checks), ...judgeRows(actors, checks, serverActors), ...judgeSpawned(actors, checks, side, serverActors),
    ...judgeLevel(await c.rpc("sim.tic"), particles, checks, side)];
}

export async function judgeLaunch(c, inst, label) {
  await cap.waitTics(c, SETTLE_TICS);
  const faults = await judgeWorld(c, await worldOf(c), CHECKS, "offline");
  return { line: verdictLine(label, faults, `${CHECKS.length} method checks pass offline`), failed: faults.length ? 1 : 0 };
}

// [Doruk-Aksoy] What is wrong with a client's printinv after the kit ran: an item it lacks or holds another amount of, or the dust it should have lost.
export function judgeHeld(text) {
  const held = new Map([...String(text).matchAll(/^(\w+) #\d+ \((\d+\/\d+)\)/gm)].map((m) => [m[1], m[2]]));
  const faults = KIT_HOLDS.filter(([n, want]) => held.get(n) !== want).map(([n, want]) => `${n} ${held.get(n) || "missing"}, not ${want}`);
  return held.has("ZxMDust") ? [...faults, `ZxMDust ${held.get("ZxMDust")}, not removed`] : faults;
}

// [Doruk-Aksoy] The server runs the checks; every client holds their markers, the player's weapon one included, those a server cannot pass left out, and the player's own client the kit's items.
export async function judgeNetplay(set, label) {
  await cap.waitTics(set.server.c, SETTLE_TICS);
  for (const cl of set.clients) await cap.waitTics(cl.c, 10);
  const lines = [];
  let failed = 0;
  const serverActors = await worldOf(set.server.c);
  for (const [name, c] of [["server", set.server.c], ...set.clients.map((cl) => [`${cl.role} player ${cl.player}`, cl.c])]) {
    const isServer = c === set.server.c;
    const faults = await judgeWorld(c, isServer ? serverActors : await worldOf(c), onlineChecks(), isServer ? "server" : "client", isServer ? null : serverActors);
    lines.push(verdictLine(`${label} ${name}`, faults, `${onlineChecks().length} method checks pass`));
    if (faults.length) failed++;
  }
  for (const cl of set.clients.filter((m) => m.role === "player")) {
    const faults = judgeHeld(await cap.exec(cl.c, "printinv"));
    lines.push(verdictLine(`${label} player ${cl.player} inventory`, faults, `the client holds what the kit's methods gave`));
    if (faults.length) failed++;
  }
  return { lines, failed };
}

// [Doruk-Aksoy] Monsters kept offline, since the search check finds one.
export const SIDES = [{ name: "vk", launchCvars: { sv_nomonsters: 0 } }];
export const CONFIGS = [
  { name: "snap", players: 1, observers: 1, serverCvars: SNAP_SERVER_CVARS },
  { name: "snap3", players: 1, observers: 1, serverCvars: { ...SNAP_SERVER_CVARS, fua_snap_nolegacy: 3 } }];

// [Doruk-Aksoy] The checks in UZDoom, judged by its log since no world rpc reaches it.
export function runInUzdoom({ dir = tempDir("decoratemethods-uz-"), run = runUzdoom } = {}) {
  const file = path.join(dir, "decoratemethods-uz.pk3");
  fs.writeFileSync(file, buildPk3(false));
  const log = run({ pk3: file, map: "MAP01", chain: `wait ${SETTLE_TICS};quit`, dir: path.join(dir, "run"), timeoutMs: 90000 });
  const faults = judgeLogVerdicts(log, checksFor(false));
  return { line: verdictLine("uzdoom", faults, `${checksFor(false).length} method checks pass in UZDoom`), failed: faults.length ? 1 : 0 };
}

if (process.argv.includes("--uzdoom") && isMain(import.meta.url)) {
  const r = runInUzdoom();
  console.log(r.line);
  process.exit(r.failed ? 1 : 0);
} else {
  runScenarioIfMain(import.meta.url, () => ({ name: "decoratemethods", wad: buildPk3(), maps: ["MAP01"], sides: SIDES, configs: CONFIGS, judgeLaunch, judgeNetplay }),
    compareOfflineAndOnline);
}
