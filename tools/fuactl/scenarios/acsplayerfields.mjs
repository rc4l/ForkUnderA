// [Doruk-Aksoy] A player pawn's fields through ACS handles (features/acs-player-fields): exit 0 when fua_GetField reads two classes' player properties,
// fua_SetField's writes take effect where play shows them and refuse meta fields, bad names and other actors, fua_HandlePlayer and fua_HandleMatches
// tell a player, a voodoo doll, a playerless pawn, a monster, a morphed player and items apart, and a savegame keeps what the scripts wrote.
//
// usage:  node scenarios/acsplayerfields.mjs
import { UdmfMap, wad, mapLumps, pk3 } from "../src/udmf.mjs";
import { acsScripts, callFunc, ACSF, PCD, SCRIPT } from "../src/acs.mjs";
import { THING } from "../src/doomnums.mjs";
import { runScenarioIfMain, compareEachLaunch, MUTE } from "../src/template.mjs";
import * as cap from "../src/capture.mjs";
import { logged } from "./acshandles.mjs";

const ROOM = { heightfloor: 0, heightceiling: 256, texturefloor: "FLOOR4_8", textureceiling: "CEIL3_5", lightlevel: 192 };
export const FN = { GetActorHandle: 24020, HandlePlayer: 24025, HandleMatches: 24026, GetField: 24030, SetField: 24031, GetUserVariable: 25,
  StrCmp: 63, GetActorViewHeight: 14, SpawnForced: ACSF.SpawnForced, QueryCreate: 24040, QueryFilter: 24043, FindActorsOfClass: 24046, FoundActor: 24047 };
export const TID = { pawn: 41, imp: 31, berserk: 61, shotgun: 62 };
export const FQ = { CLASS: 1, MONSTER: 5, PLAYER: 6, EXCLUDE: 14 };
const ONE = 65536;
export const DECORATE = [
  "Actor ZxFieldPlayer : DoomPlayer",
  "{",
  "\tPlayer.JumpZ 12",
  "\tPlayer.UseRange 100",
  "\tPlayer.ViewBob 0.5",
  "\tPlayer.ViewBobSpeed 10",
  "\tPlayer.FlyBob 2",
  "\tPlayer.WaterClimbSpeed 0",
  "\tPlayer.ForwardMove 0.5, 0.5",
  "\tPlayer.GroundFriction 3",
  "\tPlayer.MaxHealth 150",
  "\tPlayer.MorphWeapon \"Chainsaw\"",
  "\tPlayer.HexenArmor 10, 20, 30, 40, 50",
  "}",
  "Actor ZxMorphPlayer : DoomPlayer",
  "{",
  "\tPlayer.MorphWeapon \"Fist\"",
  "}",
  "",
].join("\n");

// [Doruk-Aksoy] Every string the scripts use, by index; p1/p2/p5 tag their logs.
export const STRINGS = ["p1", " ", "ZxFieldPlayer", "JumpZ", "UseRange", "ViewBob", "ViewBobSpeed", "FlyBob", "WaterClimbSpeed", "ForwardMove1",
  "GroundFriction", "MaxHealth", "TeleportFreezeTime", "ColorRangeStart", "ColorRangeEnd", "HexenArmor", "SoundClass", "player", "MorphWeapon",
  "Chainsaw", "Face", "STF", "Slot", "Fist Chainsaw", "crouchsprite", "PLYC", "EffectActors", "BulletPuff", "ScoreIcon", "STFST01",
  "FootstepsEnabled2", "ViewHeight", "Medikit", "STC", "InvSel", "PlayerFlags", "FlechetteType", "DoomImp", "ArtiPoisonBag1", "XY",
  "NOSUCHTX", "MvType", "PlayerPawn", "Weapon", "Inventory", "CustomInventory", "NoSuchClass", "DoomPlayer", "p2", "ZxMorphPlayer", "", "p5", "ForwardMove4", "ForwardMove2", "n1", "n2", "n3", "n4"];
// [Doruk-Aksoy] A name missing from STRINGS throws, as it would otherwise push string 0 and test the wrong field.
export const S = new Proxy(Object.fromEntries(STRINGS.map((s, i) => [s, i])), {
  get: (t, k) => { if (typeof k === "string" && !(k in t)) throw new Error(`"${k}" is not in STRINGS`); return t[k]; },
});

export const fn = (name, ...args) => callFunc(FN[name], args);
const v = (n) => [PCD.PUSHSCRIPTVAR, n];
export const PLAYER = v(0), PAWN = v(1), DOLL = v(2), IMP = v(3), BERSERK = v(4), SHOTGUN = v(5);
const get = (h, name, index) => fn("GetField", h, S[name], ...(index === undefined ? [] : [index]));
const set = (h, name, value, index) => fn("SetField", h, S[name], value, ...(index === undefined ? [] : [index]));
// [Doruk-Aksoy] 0 when a text field reads `want`.
const textIs = (h, name, want, index) => fn("StrCmp", get(h, name, index), S[want]);
const matches = (h, filter, ...args) => fn("HandleMatches", h, filter, ...args);

// [Doruk-Aksoy] Script 1's checks, in order: class values on two classes, writes, refusals, then the player check and filters.
export const CHECKS = [
  { what: "DoomPlayer JumpZ", words: get(PLAYER, "JumpZ"), want: 8 * ONE },
  { what: "ZxFieldPlayer JumpZ", words: get(PAWN, "JumpZ"), want: 12 * ONE },
  { what: "DoomPlayer UseRange", words: get(PLAYER, "UseRange"), want: 64 * ONE },
  { what: "ZxFieldPlayer UseRange", words: get(PAWN, "UseRange"), want: 100 * ONE },
  { what: "DoomPlayer ViewBob", words: get(PLAYER, "ViewBob"), want: ONE },
  { what: "ZxFieldPlayer ViewBob", words: get(PAWN, "ViewBob"), want: ONE / 2 },
  { what: "DoomPlayer ViewBobSpeed", words: get(PLAYER, "ViewBobSpeed"), want: 20 * ONE },
  { what: "ZxFieldPlayer ViewBobSpeed", words: get(PAWN, "ViewBobSpeed"), want: 10 * ONE },
  { what: "DoomPlayer FlyBob", words: get(PLAYER, "FlyBob"), want: ONE },
  { what: "ZxFieldPlayer FlyBob", words: get(PAWN, "FlyBob"), want: 2 * ONE },
  { what: "DoomPlayer WaterClimbSpeed", words: get(PLAYER, "WaterClimbSpeed"), want: 7 * ONE / 2 },
  { what: "ZxFieldPlayer WaterClimbSpeed", words: get(PAWN, "WaterClimbSpeed"), want: 0 },
  { what: "DoomPlayer ForwardMove1", words: get(PLAYER, "ForwardMove1"), want: ONE },
  { what: "ZxFieldPlayer ForwardMove1", words: get(PAWN, "ForwardMove1"), want: ONE / 2 },
  { what: "DoomPlayer GroundFriction", words: get(PLAYER, "GroundFriction"), want: 6 * ONE },
  { what: "ZxFieldPlayer GroundFriction", words: get(PAWN, "GroundFriction"), want: 3 * ONE },
  { what: "ZxFieldPlayer MaxHealth", words: get(PAWN, "MaxHealth"), want: 150 },
  { what: "DoomPlayer TeleportFreezeTime", words: get(PLAYER, "TeleportFreezeTime"), want: 18 },
  { what: "DoomPlayer ColorRangeStart", words: get(PLAYER, "ColorRangeStart"), want: 112 },
  { what: "DoomPlayer ColorRangeEnd", words: get(PLAYER, "ColorRangeEnd"), want: 127 },
  { what: "ZxFieldPlayer HexenArmor[2]", words: get(PAWN, "HexenArmor", 2), want: 30 * ONE },
  { what: "DoomPlayer SoundClass is player", words: textIs(PLAYER, "SoundClass", "player"), want: 0 },
  { what: "ZxFieldPlayer MorphWeapon is Chainsaw", words: textIs(PAWN, "MorphWeapon", "Chainsaw"), want: 0 },
  { what: "DoomPlayer Face is unset", words: textIs(PLAYER, "Face", ""), want: 0 },
  { what: "DoomPlayer Slot[1] is Fist Chainsaw", words: textIs(PLAYER, "Slot", "Fist Chainsaw", 1), want: 0 },
  { what: "DoomPlayer crouchsprite is PLYC", words: textIs(PLAYER, "crouchsprite", "PLYC"), want: 0 },
  { what: "GetUserVariable(UseRange)", words: fn("GetUserVariable", 0, S.UseRange), want: 64 * ONE },
  { what: "SetField(JumpZ, 16.0)", words: set(PLAYER, "JumpZ", 16 * ONE), want: 1 },
  { what: "JumpZ after", words: get(PLAYER, "JumpZ"), want: 16 * ONE },
  { what: "SetField(GroundFriction, 4.5)", words: set(PLAYER, "GroundFriction", 9 * ONE / 2), want: 1 },
  { what: "GroundFriction after", words: get(PLAYER, "GroundFriction"), want: 9 * ONE / 2 },
  { what: "SetField(FootstepsEnabled2, 1)", words: set(PLAYER, "FootstepsEnabled2", 1), want: 1 },
  { what: "FootstepsEnabled2 after", words: get(PLAYER, "FootstepsEnabled2"), want: 1 },
  { what: "SetField(EffectActors[2], BulletPuff)", words: set(PLAYER, "EffectActors", S.BulletPuff, 2), want: 1 },
  { what: "EffectActors[2] is BulletPuff", words: textIs(PLAYER, "EffectActors", "BulletPuff", 2), want: 0 },
  { what: "SetField(ScoreIcon, STFST01)", words: set(PLAYER, "ScoreIcon", S.STFST01), want: 1 },
  { what: "ScoreIcon is STFST01", words: textIs(PLAYER, "ScoreIcon", "STFST01"), want: 0 },
  { what: "SetField(ViewHeight, 30.0)", words: set(PLAYER, "ViewHeight", 30 * ONE), want: 1 },
  { what: "GetActorViewHeight after", words: fn("GetActorViewHeight", 0), want: 30 * ONE },
  { what: "SetField(MaxHealth, 150)", words: set(PLAYER, "MaxHealth", 150), want: 1 },
  { what: "health 90 and 40 from a medikit, past the old MaxHealth", words: [PCD.PUSHNUMBER, 0, PCD.PUSHNUMBER, 0, PCD.PUSHNUMBER, 90, PCD.SETACTORPROPERTY,
    PCD.PUSHNUMBER, S.Medikit, PCD.PUSHNUMBER, 40, PCD.GIVEINVENTORY, PCD.PUSHNUMBER, 0, PCD.PUSHNUMBER, 0, PCD.GETACTORPROPERTY], want: 130 },
  { what: "SetField(ForwardMove4, 0.25)", words: set(PLAYER, "ForwardMove4", ONE / 4), want: 1 },
  { what: "SetField(Face)", words: set(PLAYER, "Face", S.STC), want: 0 },
  { what: "SetField(InvSel)", words: set(PLAYER, "InvSel", 0), want: 0 },
  { what: "SetField(PlayerFlags)", words: set(PLAYER, "PlayerFlags", 1), want: 0 },
  { what: "SetField(FlechetteType, DoomImp)", words: set(PLAYER, "FlechetteType", S.DoomImp), want: 0 },
  { what: "SetField(FlechetteType, ArtiPoisonBag1)", words: set(PLAYER, "FlechetteType", S.ArtiPoisonBag1), want: 1 },
  { what: "SetField(crouchsprite, XY)", words: set(PLAYER, "crouchsprite", S.XY), want: 0 },
  { what: "SetField(ScoreIcon, NOSUCHTX)", words: set(PLAYER, "ScoreIcon", S.NOSUCHTX), want: 0 },
  { what: "SetField(MvType, 7)", words: set(PLAYER, "MvType", 7), want: 0 },
  { what: "SetField(EffectActors[3])", words: set(PLAYER, "EffectActors", S.BulletPuff, 3), want: 0 },
  { what: "SetField(an imp's JumpZ)", words: set(IMP, "JumpZ", ONE), want: 0 },
  { what: "an imp's JumpZ", words: get(IMP, "JumpZ"), want: 0 },
  { what: "HandlePlayer(player)", words: fn("HandlePlayer", PLAYER), want: 0 },
  { what: "HandlePlayer(doll)", words: fn("HandlePlayer", DOLL), want: -1 },
  { what: "HandlePlayer(doll, dolls)", words: fn("HandlePlayer", DOLL, 1), want: 0 },
  { what: "HandlePlayer(a playerless pawn, dolls)", words: fn("HandlePlayer", PAWN, 1), want: -1 },
  { what: "HandlePlayer(imp)", words: fn("HandlePlayer", IMP), want: -1 },
  { what: "HandlePlayer(0)", words: fn("HandlePlayer", 0), want: -1 },
  { what: "player is a PlayerPawn", words: matches(PLAYER, FQ.CLASS, S.PlayerPawn), want: 1 },
  { what: "imp is a PlayerPawn", words: matches(IMP, FQ.CLASS, S.PlayerPawn), want: 0 },
  { what: "imp is a monster", words: matches(IMP, FQ.MONSTER), want: 1 },
  { what: "player is a monster", words: matches(PLAYER, FQ.MONSTER), want: 0 },
  { what: "player is a player", words: matches(PLAYER, FQ.PLAYER), want: 1 },
  { what: "shotgun is a Weapon", words: matches(SHOTGUN, FQ.CLASS, S.Weapon), want: 1 },
  { what: "shotgun is an Inventory", words: matches(SHOTGUN, FQ.CLASS, S.Inventory), want: 1 },
  { what: "shotgun is exactly Weapon", words: matches(SHOTGUN, FQ.CLASS, S.Weapon, 0), want: 0 },
  { what: "berserk is a CustomInventory", words: matches(BERSERK, FQ.CLASS, S.CustomInventory), want: 1 },
  { what: "shotgun is a CustomInventory", words: matches(SHOTGUN, FQ.CLASS, S.CustomInventory), want: 0 },
  { what: "player is a NoSuchClass", words: matches(PLAYER, FQ.CLASS, S.NoSuchClass), want: 0 },
  { what: "an unknown filter", words: matches(IMP, 99), want: 0 },
  { what: "handle 0 a monster", words: matches(0, FQ.MONSTER), want: 0 },
];

// [Doruk-Aksoy] Script 2: the morphed player is still player 0 and a ZxMorphPlayer, then unmorphed.
export const MORPH = [
  { what: "MorphActor", words: [PCD.PUSHNUMBER, 0, PCD.PUSHNUMBER, S.ZxMorphPlayer, PCD.PUSHNUMBER, S[""], PCD.PUSHNUMBER, 0, PCD.PUSHNUMBER, 0,
    PCD.PUSHNUMBER, S[""], PCD.PUSHNUMBER, S[""], PCD.MORPHACTOR], want: 1 },
  { what: "HandlePlayer(morphed)", words: fn("HandlePlayer", fn("GetActorHandle", 0)), want: 0 },
  { what: "morphed is a ZxMorphPlayer", words: matches(fn("GetActorHandle", 0), FQ.CLASS, S.ZxMorphPlayer), want: 1 },
  { what: "UnMorphActor", words: [PCD.PUSHNUMBER, 0, PCD.PUSHNUMBER, 1, PCD.UNMORPHACTOR], want: 1 },
];

// [Doruk-Aksoy] Script 3 spoils what the save holds; script 5 reads it back after the load, from both save blocks.
export const SPOIL = [
  set(PLAYER, "JumpZ", ONE), set(PLAYER, "GroundFriction", ONE), set(PLAYER, "FootstepsEnabled2", 0), set(PLAYER, "ViewHeight", 20 * ONE),
  set(PLAYER, "EffectActors", S[""], 2), set(PLAYER, "ForwardMove4", ONE),
];
export const RESTORED = [
  { what: "JumpZ", words: get(PLAYER, "JumpZ"), want: 16 * ONE },
  { what: "GroundFriction", words: get(PLAYER, "GroundFriction"), want: 9 * ONE / 2 },
  { what: "FootstepsEnabled2", words: get(PLAYER, "FootstepsEnabled2"), want: 1 },
  { what: "ViewHeight", words: get(PLAYER, "ViewHeight"), want: 30 * ONE },
  { what: "GetActorViewHeight", words: fn("GetActorViewHeight", 0), want: 30 * ONE },
  { what: "EffectActors[2] is BulletPuff", words: textIs(PLAYER, "EffectActors", "BulletPuff", 2), want: 0 },
  { what: "ScoreIcon is STFST01", words: textIs(PLAYER, "ScoreIcon", "STFST01"), want: 0 },
  { what: "ForwardMove4", words: get(PLAYER, "ForwardMove4"), want: ONE / 4 },
  { what: "MaxHealth", words: get(PLAYER, "MaxHealth"), want: 150 },
];

// [Doruk-Aksoy] Handles into script vars 0-5: the player, the spawned ZxFieldPlayer, the doll (the one DoomPlayer that isn't the player, as starts give no tid),
// the imp, the berserk and the shotgun; var 6 holds the query.
export function handles() {
  return [...fn("GetActorHandle", 0), PCD.ASSIGNSCRIPTVAR, 0, ...fn("GetActorHandle", TID.pawn), PCD.ASSIGNSCRIPTVAR, 1,
    ...fn("QueryCreate"), PCD.ASSIGNSCRIPTVAR, 6, ...fn("QueryFilter", v(6), FQ.EXCLUDE, v(0)), PCD.DROP,
    ...fn("FindActorsOfClass", v(6), S.DoomPlayer, 0), PCD.DROP, ...fn("FoundActor", v(6), 0), PCD.ASSIGNSCRIPTVAR, 2,
    ...fn("GetActorHandle", TID.imp), PCD.ASSIGNSCRIPTVAR, 3,
    ...fn("GetActorHandle", TID.berserk), PCD.ASSIGNSCRIPTVAR, 4, ...fn("GetActorHandle", TID.shotgun), PCD.ASSIGNSCRIPTVAR, 5];
}

export function logChecks(tag, checks) {
  return [PCD.BEGINPRINT, PCD.PUSHNUMBER, S[tag], PCD.PRINTSTRING,
    ...checks.flatMap((c) => [PCD.PUSHNUMBER, S[" "], PCD.PRINTSTRING, ...c.words, PCD.PRINTNUMBER]), PCD.ENDLOG];
}

// [Doruk-Aksoy] The ZxFieldPlayer pawn, spawned with no player by the open script.
export function spawnPawn() {
  return [...fn("SpawnForced", S.ZxFieldPlayer, 300 * ONE, 600 * ONE, 0, TID.pawn, 0), PCD.DROP];
}

export function buildScripts() {
  return [
    { code: [...spawnPawn(), PCD.TERMINATE], type: SCRIPT.OPEN, number: 9 },
    { code: [...handles(), ...logChecks("p1", CHECKS), PCD.TERMINATE], type: SCRIPT.CLOSED, number: 1 },
    { code: [...logChecks("p2", MORPH), PCD.TERMINATE], type: SCRIPT.CLOSED, number: 2 },
    { code: [...handles(), ...SPOIL.flatMap((w) => [...w, PCD.DROP]), PCD.TERMINATE], type: SCRIPT.CLOSED, number: 3 },
    { code: [...handles(), ...logChecks("p5", RESTORED), PCD.TERMINATE], type: SCRIPT.CLOSED, number: 5 },
  ];
}

// [Doruk-Aksoy] The room: a voodoo doll's start first, so the later start is the player's; a deaf imp, a berserk and a shotgun. `withMap` adds netgame starts.
export function buildPlayerFieldsPk3({ withScripts = (s) => s, withMap = () => {} } = {}) {
  const m = new UdmfMap();
  m.room(0, 0, 1024, 1024, ROOM, () => ({ side: { texturemiddle: "STARTAN2" } }));
  m.thing({ x: 128, y: 300, angle: 0, type: 1 });
  m.thing({ x: 64, y: 64, angle: 0, type: 1 });
  m.room(2048, 0, 2560, 512, ROOM, () => ({ side: { texturemiddle: "STARTAN2" } }));
  m.thing({ x: 2300, y: 256, angle: 180, type: THING.DoomImp, id: TID.imp, ambush: true });
  m.thing({ x: 500, y: 200, angle: 0, type: THING.Berserk, id: TID.berserk });
  m.thing({ x: 600, y: 200, angle: 0, type: 2001, id: TID.shotgun });
  withMap(m);
  return pk3([{ name: "maps/MAP01.wad", data: wad(mapLumps("MAP01", m, { behavior: acsScripts(withScripts(buildScripts()), STRINGS) })) },
    { name: "decorate.txt", data: Buffer.from(DECORATE, "latin1") }]);
}

// [Doruk-Aksoy] What is wrong with a tag's logged values against its checks.
export function judgeChecks(log, tag, checks) {
  const got = logged(log, tag);
  if (!got) return [`${tag} logged nothing (${String(log).trim().slice(0, 120)})`];
  return checks.flatMap((c, i) => (got[i] === c.want ? [] : [`${c.what} read ${got[i]}, not ${c.want}`]));
}

export const SIDES = [{ name: "vk", launchCvars: { ...MUTE, sv_nomonsters: 0 } }];

export async function judgeLaunch(c, inst, label) {
  await cap.waitTics(c, 10);
  const faults = judgeChecks(await cap.exec(c, "puke 1", { quietMs: 400 }), "p1", CHECKS);
  faults.push(...judgeChecks(await cap.exec(c, "puke 2", { quietMs: 400 }), "p2", MORPH));
  await cap.exec(c, "save fuactl_playerfields.zds", { quietMs: 300 });
  await cap.exec(c, "puke 3", { quietMs: 200 });
  await cap.exec(c, "load fuactl_playerfields.zds", { quietMs: 400 });
  await cap.waitInLevel(c, undefined, { pressThrough: true });
  await cap.waitTics(c, 5);
  faults.push(...judgeChecks(await cap.exec(c, "puke 5", { quietMs: 400 }), "p5", RESTORED));
  const total = CHECKS.length + MORPH.length + RESTORED.length;
  return { line: faults.length ? `FAIL ${label}: ${faults.join("; ")}` : `PASS ${label}: ${total} player-field reads, writes, refusals, handle checks and a save round trip answer as their class and scripts say`, failed: faults.length ? 1 : 0 };
}

runScenarioIfMain(import.meta.url, () => ({ name: "acsplayerfields", wad: buildPlayerFieldsPk3(), maps: ["MAP01"], sides: SIDES, judgeLaunch }), compareEachLaunch);
