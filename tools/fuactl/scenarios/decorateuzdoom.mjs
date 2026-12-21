// [Doruk-Aksoy] UZDoom's DECORATE features ours lacked (features/decorate-uzdoom), one check actor each that spawns a pass or fail marker: exit 0 when every check passes offline, on a server and on each of its clients.
//
// usage:  node scenarios/decorateuzdoom.mjs [--uzdoom]   (--uzdoom runs the checks ours shares with UZDoom in a UZDoom build instead)
import fs from "node:fs";
import os from "node:os";
import path from "node:path";
import { UdmfMap, wad, mapLumps, pk3 } from "../src/udmf.mjs";
import { acsScripts, callFunc, ACSF, PCD, SCRIPT } from "../src/acs.mjs";
import { THING, SPECIAL } from "../src/doomnums.mjs";
import { runScenarioIfMain, compareOfflineAndOnline, isMain } from "../src/template.mjs";
import { runUzdoom } from "../src/uzdoom.mjs";
import * as cap from "../src/capture.mjs";
import { SNAP_SERVER_CVARS, LEGACY_SERVER_CVARS, addClient } from "../src/netplay.mjs";
import { actorDef, dummy, spawn, jumpIf, all, checkActor, judgeMarkers, judgeLogVerdicts, verdictLine as verdict } from "../src/decoratechecks.mjs";

const ROOM = { heightfloor: 0, heightceiling: 256, texturefloor: "FLOOR4_8", textureceiling: "CEIL3_5", lightlevel: 192 };
// [Doruk-Aksoy] Taller than wide, so new checks add rows and every older one keeps its spot and neighbours.
export const ROOM_SIZE = 2048, ROOM_HEIGHT = 5120, SPACING = 192, FIRST_NUM = 31000;
// [Doruk-Aksoy] ACS's SetUserVariable and GetUserVariable function numbers (p_acs.cpp EACSFunctions).
const ACSF_SET_USER_VAR = 24, ACSF_GET_USER_VAR = 25;
export const STRINGS = ["user_f", "user_i", "user_h"];
// [Doruk-Aksoy] The string CVar the cvarstring check reads, with the user variable's name it holds.
export const CVARINFO_NAME = "zx_varname";
export const CVARINFO_NOSAVE = "zx_nosavevar", CVARINFO_CHEAT = "zx_cheatvar", CVARINFO_MIXED = "zx_mixedvar", CVARINFO_FLAG = "zx_flagvar", CVARINFO_COLOUR = "zx_colourvar";
export const CVARINFO = `server string ${CVARINFO_NAME} = "user_n";\nserver string ${CVARINFO_MIXED} = "MixedVal";\nserver string ${CVARINFO_FLAG} = "NOGRAVITY";\n`
  + `nosave int ${CVARINFO_NOSAVE} = 4;\nserver cheat int ${CVARINFO_CHEAT} = 3;\nserver string ${CVARINFO_COLOUR} = "ff 00 00";\n`;
// [Doruk-Aksoy] A skill with UZDoom's HealthFactor and ArmorFactor, each read after its '=' (uzdoom@f7cdb28eac), and a list menu of UZDoom's Size and coloured StaticText.
export const MAPINFO = 'skill zxfactors\n{\n\tName = "ZX factors"\n\tHealthFactor = 0.5\n\tArmorFactor = 0.5\n}\n';
// [Doruk-Aksoy] The GLDEFS light the attachlight check attaches by name.
export const ATTACH_DEF = "ZXATTACHDEF";
export const GLDEFS = `pointlight ${ATTACH_DEF}\n{\n\tcolor 0 1 0\n\tsize 40\n}\n`;
export const MENUDEF = 'ListMenu "ZxSizedMenu"\n{\n\tSize 640, 400\n\tStaticText 320, 40, "ZX sized", Gold\n\tPosition 260, 120\n\tTextItem "Back", "b", "MainMenu"\n}\n';

export { actorDef };

// [Doruk-Aksoy] A dummy at an offset that becomes self's target, master and tracer.
const pointAt = (cls, x, y, z) => spawn(cls, x, y, z, "SXF_NOCHECKPOSITION|SXF_ISTARGET|SXF_ISMASTER|SXF_ISTRACER");
const near = (expr, want, eps = 0.001) => `abs((${expr}) - (${want})) < ${eps}`;
// [Doruk-Aksoy] Whether a listed angle in degrees is want's, world.actors printing three decimals of a BAM value.
const close = (got, want) => got !== undefined && Math.abs(got - want) < 0.01;
// [Doruk-Aksoy] The states with which an actor other than the check gives check `id` its verdict.
const verdictFrom = (kind, id) => [`TNT1 A 0 A_Log("zxcheck ${id} ${kind}")`, spawn(`Zx${kind === "pass" ? "Pass" : "Fail"}_${id}`, 0, 0, 0), "TNT1 A -1", "Stop"];
// [Doruk-Aksoy] The comment that marks a line UZDoom's ambiguous-self warning must name ("ambiguous") or must not ("none").
const warnMark = (kind) => `// zxwarn ${kind}`;
// [Doruk-Aksoy] A CustomInventory whose spawn states, run as the item itself, set and read its own variable, under States(Actor) when qualified.
const ownVarItem = (name, id, qualified) => [`actor ${name} : CustomInventory`, "{", "\tvar int user_c;", "\t+NOGRAVITY", `\tStates${qualified ? "(Actor)" : ""}`, "\t{",
  "\tSpawn:", ...["TNT1 A 1", 'TNT1 A 0 A_SetUserVar("user_c", 5)', `TNT1 A 0 A_JumpIf(user_c == 5, "Right") ${warnMark(qualified ? "none" : "ambiguous")}`,
    ...verdictFrom("fail", id)].map((st) => `\t\t${st}`), "\tRight:", ...verdictFrom("pass", id).map((st) => `\t\t${st}`), "\t}", "}"].join("\n") + "\n";
// [Doruk-Aksoy] A CustomInventory whose Pickup state, run with its taker as self, reads its own variable, which must give the taker's `want`.
// [Doruk-Aksoy] A CustomInventory whose Pickup chain, run with its taker as self and itself as invoker, runs `pre` and passes on reaching Right.
const invokerPickup = (name, id, pre) => [`actor ${name} : CustomInventory`, "{", "\tvar int user_c;", "\tStates", "\t{", "\tPickup:",
  ...[...pre, ...verdictFrom("fail", id)].map((st) => `\t\t${st}`), "\tRight:", ...verdictFrom("pass", id).map((st) => `\t\t${st}`), "\t}", "}"].join("\n") + "\n";
const ambiguousPickup = (name, id, want) => [`actor ${name} : CustomInventory`, "{", "\tvar int user_c;", "\tStates", "\t{", "\tPickup:",
  ...[`TNT1 A 0 A_JumpIf(user_c == ${want}, "Right") ${warnMark("ambiguous")}`, ...verdictFrom("fail", id)].map((st) => `\t\t${st}`),
  "\tRight:", ...verdictFrom("pass", id).map((st) => `\t\t${st}`), "\t}", "}"].join("\n") + "\n";
// [Doruk-Aksoy] A_CheckFlag on each flag in turn, any one unset going to Failed.
// [Doruk-Aksoy] The sprite flip render flags (renderflags at UZDoom's bits).
const FLIP_FLAGS = ["XFLIP", "YFLIP", "SPRITEFLIP", "DONTFLIP"];
// [Doruk-Aksoy] The mirror and light flags of UZDoom's second render word (renderflags2).
const RENDER2_FLAGS = ["INVISIBLEINMIRRORS", "ONLYVISIBLEINMIRRORS", "NODYNAMICLIGHTING"];
// [Doruk-Aksoy] A check that render flags set from DECORATE read as set, `changed` first cleared and set again by A_ChangeFlag.
const renderFlagCheck = (id, what, flags, changed) => ({ id, what: `${what}, set from DECORATE and by A_ChangeFlag`, props: flags.map((f) => `+${f}`),
  states: [`TNT1 A 0 A_ChangeFlag("${changed}", false)`, `TNT1 A 0 A_CheckFlag("${changed}", "Failed")`, `TNT1 A 0 A_ChangeFlag("${changed}", true)`, ...allFlagsSet(flags)] });
const allFlagsSet = (flags) => flags.flatMap((f, i) => [`TNT1 A 0 A_CheckFlag("${f}", "Flag${i}")`, "Goto Failed", `Flag${i}:`]).concat(["Goto Passed"]);
// [Doruk-Aksoy] Goes to Failed unless each flag is set or clear as `want` says, each set one jumping past its own label.
let flagLabels = 0;
const flagsState = (want) => Object.entries(want).flatMap(([f, on]) => {
  if (!on) return [`TNT1 A 0 A_CheckFlag("${f}", "Failed")`];
  const label = `Set${flagLabels++}`;
  return [`TNT1 A 0 A_CheckFlag("${f}", "${label}")`, "Goto Failed", `${label}:`];
});
// [Doruk-Aksoy] UZDoom's gameplay flags now at its bits (features/decorate-uzdoom).
export const NEW_FLAGS = ["GETOWNER", "LAXTELEFRAGDMG", "ICESHATTER", "SMASHABLE", "NOSHIELDREFLECT", "FORCEZERORADIUSDMG", "NOINFIGHTSPECIES", "FORCEINFIGHTING",
  "FRIGHTENING", "DONTFACETALKER", "HITOWNER", "RETARGETAFTERSLAM", "STOPRAILS", "MINVISIBLE", "MVISBLOCKED", "DONTFOLLOWPLAYERS", "SEEFRIENDLYMONSTERS", "ONLYSLAMSOLID",
  "NOAUTOOFFSKULLFLY", "DONTBOUNCEONSHOOTABLES", "BOUNCEONUNRIPPABLES", "DONTBOUNCEONSKY", "KEEPBOUNCEANGLE", "BOUNCEMODIFIESPITCH",
  "NOFRICTION", "NOFRICTIONBOUNCE", "FALLDAMAGE", "CROSSLINECHECK", "ISPUFF",
  "SHADOWAIM", "DOSHADOWBLOCK", "SHADOWBLOCK", "SHADOWAIMVERT"];
const solidBox = (name, extra = []) => actorDef(name, ["+SOLID", "+NOGRAVITY", "Radius 16", "Height 56", ...extra]);
// [Doruk-Aksoy] n tics of A_Chase with no attack states and the given CHF_ flags.
const chaseTics = (n, flags) => Array(n).fill(`TNT1 A 1 A_Chase("None", "None", ${flags})`);
const TARGET_PROPS = ["Health 1000", "+SHOOTABLE", "+NOGRAVITY", "PainChance 0", "Radius 8", "Height 16"];
// [Doruk-Aksoy] A blast's target that judges itself three tics in by `test`: a pass, else nothing, a fail (fail), or only a fail and no pass (only).
const blastTarget = (name, id, test, otherwise = "nothing", extra = []) => actorDef(name, [...TARGET_PROPS, ...extra],
  ["TNT1 A 3", `TNT1 A 0 A_JumpIf(${test}, "Yes")`, ...(otherwise === "nothing" ? ["Stop"] : verdictFrom("fail", id)),
    "Yes:", ...(otherwise === "only" ? ["TNT1 A -1", "Stop"] : verdictFrom("pass", id))]);
// [Doruk-Aksoy] A child to be killed and raised, whose Raise state gives the verdict.
const raiseChild = (name, raise) => actorDef(name, ["Health 10", "+SHOOTABLE", "+NOGRAVITY", "PainChance 0", "Radius 16", "Height 56"],
  ["TNT1 A -1", "Stop", "Death:", "TNT1 A -1", "Stop", "Raise:", ...raise]);
// [Doruk-Aksoy] A_RadiusGive's checks: each gives its own token to monsters it spawns, with a range of 100 that reaches no other check's actors.
const gift = (id) => `ZxGift_${id}`;
const giftDefs = (id, receivers = []) => actorDef(`${gift(id)} : Inventory`, ["Inventory.MaxAmount 10"])
  + receivers.map(([name, extra = []]) => actorDef(name, [...TARGET_PROPS, "+ISMONSTER", ...extra], ["TNT1 A -1", "Stop", "Death:", "TNT1 A -1", "Stop"])).join("");
const radiusGive = (id, flags, rest = "") => `TNT1 A 0 A_RadiusGive("${gift(id)}", 100, ${flags}|RGF_NOSIGHT, 1${rest})`;
const got = (id, ptr) => `CountInv("${gift(id)}", ${ptr})`;
const asMaster = "SXF_NOCHECKPOSITION|SXF_ISMASTER", asTracer = "SXF_NOCHECKPOSITION|SXF_ISTRACER", asTarget = "SXF_NOCHECKPOSITION|SXF_ISTARGET";
// [Doruk-Aksoy] UZDoom's item and weapon flags, and the stock items its own definitions give them (UZDoom's zscript/actors).
const ITEM_FLAGS = ["NOTELEPORTFREEZE", "NOSCREENBLINK", "ISARMOR", "ISHEALTH", "ISKEYITEM"], WEAPON_FLAGS = ["NODEATHDESELECT", "NODEATHINPUT"];
const STOCK_ITEM_FLAGS = [["Stimpack", "ISHEALTH"], ["Soulsphere", "ISHEALTH"], ["Berserk", "ISHEALTH"], ["Megasphere", "ISHEALTH"], ["Megasphere", "ISARMOR"],
  ["GreenArmor", "ISARMOR"], ["ArmorBonus", "ISARMOR"], ["BlueCard", "ISKEYITEM"], ["PowerSpeed", "NOTELEPORTFREEZE"]];
// [Doruk-Aksoy] A shootable thing a BFG ray can find, a 10-damage spray of 40 rays reaching 100 (its flags left off when null, as old builds take no more), and a jump when one was hurt.
const bfgTarget = (name, extra = []) => actorDef(name, [...TARGET_PROPS, ...extra]);
const bfgSpray = (spray, flags = null) => `TNT1 A 0 A_BFGSpray("${spray}", 40, 15, 90, 100, 32, 10${flags === null ? "" : `, ${flags}`})`;
// [Doruk-Aksoy] A target as tall as a player, which a level rail from a check hits.
const tallTarget = (name) => actorDef(name, [...TARGET_PROPS.filter((p) => !p.startsWith("Height")), "Height 56"]);
const hurt = (ptr, to) => [`TNT1 A 0 A_JumpIfHealthLower(1000, "${to}", ${ptr})`];
// [Doruk-Aksoy] The shadow aim checks' marks, blockers and target, defined once with shadowaim, and four A_FaceTarget calls each followed by `after`.
const SHADOW_DEFS = dummy("ZxShadowMark", ["+SHADOW"]) + dummy("ZxPlainMark") + actorDef("ZxShadowWall", ["+NOGRAVITY", "+SHADOWBLOCK", "Radius 8", "Height 56"])
  + actorDef("ZxShadowWallFree", ["+NOGRAVITY", "+SHADOWBLOCK", "ShadowPenaltyFactor 0", "Radius 8", "Height 56"]) + bfgTarget("ZxShadowTarget", ["+SHADOW", "+NOBLOOD"]);
const shadowFaces = (args, after) => [0, 1, 2, 3].flatMap(() => [`TNT1 A 0 A_FaceTarget(${args})`, after()]);
// [Doruk-Aksoy] A face's angle off its target, and its pitch off level, where ours reads pitch from 0 to 360 and UZDoom from -90 to 90.
const SHADOW_OFF_ANGLE = "abs(GetAngle(GAF_RELATIVE)) > 0.01", SHADOW_OFF_PITCH = "pitch < -0.01 || (pitch > 0.01 && pitch < 359.99)";
const SHADOW_BULLET = 'TNT1 A 0 A_CustomBulletAttack(0, 0, 1, 10, "BulletPuff", 0, CBAF_AIMFACING|CBAF_NORANDOM)';
// [Doruk-Aksoy] Goes to Failed unless an expression holds.
const need = (expr) => `TNT1 A 0 A_JumpIf(!(${expr}), "Failed")`;
// [Doruk-Aksoy] A still missile that passes when it starts at `want`, and how a check fires it straight ahead from 40 up.
const bobShot = (name, id, want) => actorDef(name, ["Projectile", "Speed 0", "Radius 2", "Height 2", "Damage 0"],
  ["TNT1 A 1", `TNT1 A 0 A_JumpIf(${near("z", want, 0.2)}, "Right")`, ...verdictFrom("fail", id), "Right:", ...verdictFrom("pass", id)]);
const fireBobShot = (name) => `TNT1 A 0 A_SpawnProjectile("${name}", 40, 0, 0, CMF_AIMDIRECTION)`;
// [Doruk-Aksoy] A check's slope runs east from SLOPE_X0 to SLOPE_X1 of it, a slider dropping onto its middle and judged 14 tics on.
export const SLOPE_X0 = 48, SLOPE_X1 = 112, SLOPE_RISE = 128;
const SLOPE_MID = (SLOPE_X0 + SLOPE_X1) / 2;
const slider = (name, id, props, test) => actorDef(name, ["Radius 8", "Height 16", "+SOLID", ...props],
  ["TNT1 A 14", `TNT1 A 0 A_JumpIf(${test}, "Right")`, ...verdictFrom("fail", id), "Right:", ...verdictFrom("pass", id)]);

// [Doruk-Aksoy] Each check: its states (ending at Pass, or falling to Fail), its properties, extra actors, and fua when only ours has it.
export const CHECKS = [
  { id: "minmax", what: "Min, Max (int when every argument is)", states: [jumpIf(all("Min(3, -2, 7) == -2", "Max(3, -2, 7, 4) == 7", "Min(7, 3) / 2 == 1"))] },
  { id: "clamp", what: "Clamp", states: [jumpIf(all("Clamp(15, 0, 10) == 10", "Clamp(-5, 0, 10) == 0", "Clamp(5, 10, 0) == 0"))] },
  { id: "rounding", what: "Floor, Ceil, Round", states: [jumpIf(all("Floor(1.5) == 1", "Floor(-1.5) == -2", "Ceil(1.25) == 2", "Round(2.5) == 3", "Round(-2.5) == -3"))] },
  { id: "trig", what: "Tan, ACos, ASin, ATan in degrees", states: [jumpIf(all(near("Tan(45)", 1), near("ACos(0)", 90), near("ASin(1)", 90), near("ATan(1)", 45)))] },
  { id: "atan2", what: "ATan2, VectorAngle", states: [jumpIf(all(near("ATan2(1, 0)", 90), near("VectorAngle(0, 1)", 90), near("VectorAngle(-1, -1)", -135)))] },
  { id: "explog", what: "Exp, Log, Log10, CosH, SinH, TanH",
    states: [jumpIf(all(near("Log(Exp(2))", 2), near("Log10(1000)", 3), near("CosH(0)", 1), near("SinH(0)", 0), near("TanH(100)", 1)))] },
  { id: "countinv", what: "CountInv", defs: actorDef("ZxToken : Inventory", ["Inventory.MaxAmount 10"]) + actorDef("ZxToken2 : Inventory"),
    states: ['TNT1 A 0 A_GiveInventory("ZxToken", 3)', jumpIf(all('CountInv("ZxToken") == 3', 'CountInv("ZxToken2") == 0'))] },
  { id: "health", what: "GetSpawnHealth, GetGibHealth", props: ["Health 77", "GibHealth 20"], states: [jumpIf(all("GetSpawnHealth() == 77", "GetGibHealth() == -20"))] },
  { id: "missiledamage", what: "GetMissileDamage", props: ["Damage 5"], states: [jumpIf("GetMissileDamage(0, 1) == 5")] },
  // [Doruk-Aksoy] A_SpawnItemEx's positive yofs is to the right, as UZDoom's xofs*s - yofs*c puts it, so the dummy is south of a check facing east.
  { id: "distangle", what: "GetDistance, GetAngle", defs: dummy("ZxDistDummy"),
    states: [pointAt("ZxDistDummy", 0, 64, 32), jumpIf(all(near("GetDistance(false)", 64), near("GetDistance(true)", Math.hypot(64, 32)),
      near("GetAngle(0)", -90), near("GetAngle(GAF_RELATIVE)", -90), near("GetAngle(GAF_SWITCH)", 90)))] },
  { id: "zat", what: "GetZAt on the floor, a step and the ceiling", step: true,
    states: [jumpIf(all("GetZAt(0) == 0", "GetZAt(96, 0) == 32", "GetZAt(0, 0, 0, GZF_CEILING) == 256", "GetZAt(96, 0, 0, GZF_ABSOLUTEANG) == 32"))] },
  { id: "playerish", what: "GetCrouchFactor, GetPlayerInput, OverlayX/Y on a monster",
    states: [jumpIf(all("GetCrouchFactor(AAPTR_DEFAULT) == 1", "GetPlayerInput(INPUT_BUTTONS, AAPTR_DEFAULT) == 0", "OverlayX(0) == 0", "OverlayY(0) == 0"))] },
  { id: "cvar", what: "GetCVar", states: [jumpIf('GetCVar("sv_gravity") == 800')] },
  { id: "countprox", what: "CountProximity", defs: dummy("ZxProxA"),
    states: [spawn("ZxProxA", 40, 0, 0), spawn("ZxProxA", 0, 40, 0), spawn("ZxProxA", -40, 0, 0), spawn("ZxProxA", 0, -90, 0),
      jumpIf(all('CountProximity("ZxProxA", 60) == 3', 'CountProximity("ZxProxA", 100) == 4'))] },
  { id: "checkprox", what: "A_CheckProximity", defs: dummy("ZxProxB"),
    states: [spawn("ZxProxB", 40, 0, 0), spawn("ZxProxB", -40, 0, 0), 'TNT1 A 0 A_CheckProximity("Failed", "ZxProxB", 60, 3)',
      'TNT1 A 0 A_CheckProximity("Passed", "ZxProxB", 60, 2, CPXF_EXACT)'] },
  { id: "fields", what: "the actor fields UZDoom's DECORATE reads", props: ["Gravity 0.5", "MaxStepHeight 30", "MaxDropOffHeight 40", "PainThreshold 7",
    "BounceFactor 0.5", "DamageFactor 0.25", "ProjectilePassHeight 10", "MeleeThreshold 64", "MaxTargetRange 512", "FloatSpeed 7", "Threshold 42"],
    states: [jumpIf(all("gravity == 0.5", "MaxStepHeight == 30", "MaxDropOffHeight == 40", "PainThreshold == 7", "bouncefactor == 0.5", "DamageFactor == 0.25",
      "projectilepassheight == 10", "meleethreshold == 64", "maxtargetrange == 512", "FloatSpeed == 7", "Friction == 1", "threshold == 42"))] },
  { id: "tics", what: "tics", states: ['TNT1 A 5 A_JumpIf(tics == 5, "Passed")'] },
  { id: "uservarfloat", what: "float user variables and their setters", vars: ["var float user_f;", "var float user_a[3];", "var int user_i;", "var float user_g;"],
    states: ['TNT1 A 0 A_SetUserVarFloat("user_f", 1.25)', 'TNT1 A 0 A_SetUserArrayFloat("user_a", 2, -0.5)', 'TNT1 A 0 A_SetUserVarFloat("user_i", 2.9)',
      'TNT1 A 0 A_SetUserVar("user_g", 3)', jumpIf(all("user_f == 1.25", "user_a[2] == -0.5", "user_a[0] == 0", "user_i == 2", "user_g == 3"))] },
  { id: "uservaracs", what: "ACS reading and writing a float user variable as 16.16", vars: ["var float user_f;", "var int user_i;", "var float user_h;"],
    states: ['TNT1 A 0 A_SetUserVarFloat("user_f", 1.25)', 'TNT1 A 0 A_SetUserVar("user_i", 7)', 'TNT1 A 0 ACS_NamedExecuteWithResult("zxsetfloat")',
      jumpIf(all('ACS_NamedExecuteWithResult("zxgetfloat") == 81920', 'ACS_NamedExecuteWithResult("zxgetint") == 7', "user_h == 2.5"))] },
  { id: "selfdamage", what: "A_DamageSelf's src and SelfDamageFactor", props: ["Health 100", "+SHOOTABLE", "PainChance 0", "SelfDamageFactor 0.5"],
    states: ['TNT1 A 0 A_DamageSelf(10, "None", 0, "None", "None", AAPTR_DEFAULT, AAPTR_DEFAULT)', 'TNT1 A 0 A_JumpIf(health != 95, "Failed")',
      'TNT1 A 0 A_DamageSelf(10, "None", 0, "None", "None", AAPTR_NULL, AAPTR_NULL)', jumpIf("health == 85")] },
  { id: "explode", what: "A_Explode's damagetype and nailrange, XF_EXPLICITDAMAGETYPE still hurting", verdictBy: "ZxBlastTarget",
    defs: actorDef("ZxBlastTarget", ["Health 100", "+SHOOTABLE", "+NOGRAVITY", "PainChance 0", "Radius 8", "Height 16"],
      ["TNT1 A 4", 'TNT1 A 0 A_JumpIf(health < 100, "Hit")', "TNT1 A -1", "Stop", "Hit:", 'TNT1 A 0 A_Log("zxcheck explode pass")',
        spawn("ZxPass_explode", 0, 0, 0), "TNT1 A -1", "Stop"]),
    states: [spawn("ZxBlastTarget", 48, 0, 0), "TNT1 A 1",
      'TNT1 A 0 A_Explode(40, 128, XF_EXPLICITDAMAGETYPE|XF_NOSPLASH, false, 0, 0, 10, "BulletPuff", "None", MISSILERANGE)', "TNT1 A -1", "Stop"] },
  // [Doruk-Aksoy] UZDoom's parameter types and defaults: a target's edge 64.25 away is in a 64.5 blast's reach, not a whole 64's.
  { id: "explodefrac", what: "A_Explode's fractional distance reaches what a whole one misses", verdictBy: "ZxFracTarget",
    defs: actorDef("ZxFracTarget", ["Health 100", "+SHOOTABLE", "+NOGRAVITY", "PainChance 0", "Radius 8", "Height 16"],
      ["TNT1 A 4", 'TNT1 A 0 A_JumpIf(health < 100, "Hit")', "TNT1 A -1", "Stop", "Hit:", 'TNT1 A 0 A_Log("zxcheck explodefrac pass")',
        spawn("ZxPass_explodefrac", 0, 0, 0), "TNT1 A -1", "Stop"]),
    states: [spawn("ZxFracTarget", 72.25, 0, 0), "TNT1 A 1", "TNT1 A 0 A_Explode(1000, 64.5, XF_NOSPLASH)", "TNT1 A -1", "Stop"] },
  { id: "spawnofsfrac", what: "A_SpawnProjectile's fractional side offset", defs: actorDef("ZxOfsOk : Inventory")
      + actorDef("ZxOfsBall", ["Projectile", "Speed 0", "Radius 2", "Height 2"], ["TNT1 A 1",
        `TNT1 A 0 A_JumpIf(${near("GetDistance(false, AAPTR_TARGET)", 0.5, 0.01)}, "Ok")`, "Stop", "Ok:", 'TNT1 A 0 A_GiveInventory("ZxOfsOk", 1, AAPTR_TARGET)', "Stop"]),
    states: ['TNT1 A 0 A_SpawnProjectile("ZxOfsBall", 32, 0.5, 0, CMF_AIMDIRECTION)', "TNT1 A 3", jumpIf('CountInv("ZxOfsOk")')] },
  { id: "teleportmin", what: "A_Teleport's default mindist of 128 passes over a spot 64 away, which a mindist of 32 takes",
    defs: actorDef("ZxTeleSpot : SpecialSpot") + dummy("ZxTeleHome"),
    states: [spawn("ZxTeleSpot", 64, 0, 0), spawn("ZxTeleHome", 0, 0, 0, "SXF_NOCHECKPOSITION|SXF_ISTARGET"), "TNT1 A 1",
      'TNT1 A 0 A_Teleport("", "ZxTeleSpot")', need("GetDistance(false, AAPTR_TARGET) < 1"),
      'TNT1 A 0 A_Teleport("", "ZxTeleSpot", "", 0, 32)', jumpIf("GetDistance(false, AAPTR_TARGET) > 60")] },
  { id: "weaponsound", what: "A_PlayWeaponSound's fullvol loads and runs", states: ['TNT1 A 0 A_PlayWeaponSound("weapons/pistol", true)', "Goto Passed"] },
  { id: "closernoz", what: "A_JumpIfCloser's noz", defs: dummy("ZxHighDummy", ["Height 16"]),
    states: [pointAt("ZxHighDummy", 50, 0, 200), 'TNT1 A 0 A_JumpIfCloser(100, "Failed")', 'TNT1 A 0 A_JumpIfCloser(100, "Passed", true)'] },
  { id: "setscale", what: "A_SetScale's usezero", scale: [2, 0], states: ["TNT1 A 0 A_SetScale(2, 0, AAPTR_DEFAULT, true)", jumpIf(all("scaleX == 2", "scaleY == 0"))] },
  { id: "spawnis", what: "A_SpawnItemEx's SXF_ISTARGET, ISMASTER, ISTRACER", defs: dummy("ZxIsDummy"),
    states: [pointAt("ZxIsDummy", 64, 0, 0), jumpIf(all("IsPointerEqual(AAPTR_TARGET, AAPTR_MASTER)", "IsPointerEqual(AAPTR_MASTER, AAPTR_TRACER)", near("GetDistance(false)", 64)))] },
  { id: "species", what: "A_CheckSpecies, A_SetSpecies", props: ['Species "ZxSpec"'],
    states: ['TNT1 A 0 A_CheckSpecies("Next", "ZxSpec")', "Goto Failed", "Next:", 'TNT1 A 0 A_SetSpecies("ZxOther")', 'TNT1 A 0 A_CheckSpecies("Failed", "ZxSpec")',
      'TNT1 A 0 A_CheckSpecies("Passed", "ZxOther")'] },
  { id: "highlow", what: "A_JumpIfHigherOrLower", defs: dummy("ZxUpDummy", ["Height 16"]), props: ["Height 56"],
    states: [pointAt("ZxUpDummy", 32, 0, 100), 'TNT1 A 0 A_JumpIfHigherOrLower("Passed", "Failed")'] },
  // [Doruk-Aksoy] Solid, since an actor that is not passes through solid ones in UZDoom too.
  { id: "checkblock", what: "A_CheckBlock", props: ["+SOLID", "Radius 16", "Height 56"], defs: actorDef("ZxBlocker", ["+SOLID", "+NOGRAVITY", "Radius 16", "Height 56"]),
    states: [spawn("ZxBlocker", 40, 0, 0), 'TNT1 A 0 A_CheckBlock("Failed", 0, AAPTR_DEFAULT, -80, 0)', 'TNT1 A 0 A_CheckBlock("Passed", 0, AAPTR_DEFAULT, 30, 0)'] },
  { id: "setters", what: "A_SetFloatSpeed, A_SetPainThreshold", states: ["TNT1 A 0 A_SetFloatSpeed(9)", "TNT1 A 0 A_SetPainThreshold(4)", jumpIf(all("FloatSpeed == 9", "PainThreshold == 4"))] },
  { id: "logs", what: "A_Log, A_LogInt and A_LogFloat's local, and A_LogFloat", states: ['TNT1 A 0 A_Log("zxlog", false)', "TNT1 A 0 A_LogInt(3, true)", "TNT1 A 0 A_LogFloat(1.5)", "Goto Passed"] },
  { id: "props", what: "the class properties load (groups, MissileChanceMult, StealthAlpha, FriendlySeeBlocks, MinRespawnTics, RespawnDice, DefThreshold)",
    props: ["InfightingGroup 1", "ProjectileGroup -1", "SplashGroup 2", "MissileChanceMult 0.5", "StealthAlpha 0.25", "FriendlySeeBlocks 4", "MinRespawnTics -2",
      "RespawnDice 8", "DefThreshold 50"], states: ["Goto Passed"] },
  { id: "newflags", what: "UZDoom's gameplay flags set from DECORATE", props: NEW_FLAGS.map((f) => `+${f}`), states: allFlagsSet(NEW_FLAGS) },
  renderFlagCheck("renderflips", "UZDoom's sprite flip render flags", FLIP_FLAGS, "SPRITEFLIP"),
  renderFlagCheck("render2flags", "UZDoom's mirror and light render flags", RENDER2_FLAGS, "NODYNAMICLIGHTING"),
  renderFlagCheck("rollcenter", "UZDoom's ROLLCENTER", ["ROLLSPRITE", "ROLLCENTER"], "ROLLCENTER"),
  renderFlagCheck("squarepixels", "UZDoom's square pixel flags", ["SQUAREPIXELS", "STRETCHPIXELS"], "STRETCHPIXELS"),
  renderFlagCheck("facecamera", "UZDoom's face-camera billboard flags", ["BILLBOARDFACECAMERA", "BILLBOARDNOFACECAMERA"], "BILLBOARDNOFACECAMERA"),
  renderFlagCheck("zdoomtrans", "UZDoom's ZDOOMTRANS", ["ZDOOMTRANS"], "ZDOOMTRANS"),
  renderFlagCheck("interpflags", "UZDoom's interpolation flags", ["INTERPOLATEANGLES", "DONTINTERPOLATE", "INTERPOLATESCALE", "INTERPOLATEALPHA"], "INTERPOLATESCALE"),
  renderFlagCheck("maskrotation", "UZDoom's masked rotation flags", ["MASKROTATION", "ABSMASKANGLE", "ABSMASKPITCH"], "ABSMASKPITCH"),
  renderFlagCheck("angledroll", "UZDoom's ANGLEDROLL", ["ROLLSPRITE", "ANGLEDROLL"], "ANGLEDROLL"),
  renderFlagCheck("addlightlevel", "UZDoom's ADDLIGHTLEVEL", ["ADDLIGHTLEVEL"], "ADDLIGHTLEVEL"),
  renderFlagCheck("spriteshadowflags", "UZDoom's sprite shadow flags", ["CASTSPRITESHADOW", "NOSPRITESHADOW"], "NOSPRITESHADOW"),
  { id: "spritelookprops", what: "VisibleAngles, VisiblePitch, LightLevel and AngledRollOffset load, and LeanRoll sets its three flags",
    props: ["VisibleAngles -45, 45", "VisiblePitch -30, 30", "LightLevel 255", "AngledRollOffset 90", "LeanRoll"], states: allFlagsSet(["ROLLSPRITE", "STRETCHPIXELS", "ANGLEDROLL"]) },
  { id: "laxtelefrag", what: "+LAXTELEFRAGDMG lets DamageFactor cut telefrag damage", props: ["Health 1500000", "+SHOOTABLE", "PainChance 0", "DamageFactor 0.5", "+LAXTELEFRAGDMG"],
    states: ['TNT1 A 0 A_DamageSelf(1000000, "None", 0, "None", "None", AAPTR_DEFAULT, AAPTR_DEFAULT)', jumpIf("health == 1000000")] },
  { id: "forcezero", what: "+FORCEZERORADIUSDMG passes a zero-damage blast on (here as a forced pain)", verdictBy: "ZxZeroTarget", props: ["+FORCEZERORADIUSDMG", "+FORCEPAIN"],
    defs: actorDef("ZxZeroTarget", ["Health 100", "+SHOOTABLE", "+NOGRAVITY", "PainChance 256", "Radius 8", "Height 16"],
      ["TNT1 A -1", "Stop", "Pain:", ...verdictFrom("pass", "forcezero")]),
    states: [spawn("ZxZeroTarget", 48, 0, 0), "TNT1 A 1", 'TNT1 A 0 A_Explode(0, 128, 0)', "TNT1 A -1", "Stop"] },
  // [Doruk-Aksoy] The missile starts 64 east flying back west, and is gone before it could reach the next check.
  // [Doruk-Aksoy] DOHARMSPECIES, since a missile's own shooter is of its species and both engines' species rule would spare it.
  { id: "hitowner", what: "+HITOWNER missiles hit the one who fired them", props: ["Health 100", "+SHOOTABLE", "+SOLID", "+DOHARMSPECIES", "PainChance 0", "Radius 16", "Height 56"],
    defs: actorDef("ZxOwnMissile", ["Projectile", "+HITOWNER", "Radius 4", "Height 4", "Speed 6", "Damage 5"], ["TNT1 A 15", "Stop"]),
    states: ['TNT1 A 0 A_SpawnItemEx("ZxOwnMissile", 64, 0, 8, -6, 0, 0, 0, SXF_NOCHECKPOSITION)', "TNT1 A 20", jumpIf("health < 100")] },
  { id: "stoprails", what: "+STOPRAILS takes the rail and stops it", defs: actorDef("ZxRailStopper", ["Health 100", "+SHOOTABLE", "+NOGRAVITY", "+STOPRAILS", "PainChance 0", "Radius 8", "Height 56"])
      + actorDef("ZxRailBehind", ["Health 100", "+SHOOTABLE", "+NOGRAVITY", "PainChance 0", "Radius 8", "Height 56"]),
    states: [spawn("ZxRailStopper", 48, 0, 0, "SXF_NOCHECKPOSITION|SXF_ISMASTER"), spawn("ZxRailBehind", 96, 0, 0, "SXF_NOCHECKPOSITION|SXF_ISTARGET"), "TNT1 A 1",
      'TNT1 A 0 A_CustomRailgun(10, 0, "ff 00 00", "ff 00 00", RGF_SILENT, 0, 0, "BulletPuff", 0, 0, 128)', "TNT1 A 2",
      'TNT1 A 0 A_JumpIfHealthLower(100, "Failed", AAPTR_TARGET)', 'TNT1 A 0 A_JumpIfHealthLower(100, "Passed", AAPTR_MASTER)'] },
  // [Doruk-Aksoy] The victim goes to See only when it turns on the check, so its See state is the verdict; the check is a monster, so the victim does not take it as target when spawned.
  { id: "noinfightspecies", what: "+NOINFIGHTSPECIES never turns on its own species", props: ["+ISMONSTER", "+SHOOTABLE", 'Species "ZxSpA"'],
    defs: actorDef("ZxSpeciesVictim", ["+ISMONSTER", "+SHOOTABLE", "+NOGRAVITY", "Health 1000", "PainChance 0", 'Species "ZxSpA"', "+NOINFIGHTSPECIES"],
      ["TNT1 A -1", "Stop", "See:", ...verdictFrom("fail", "noinfightspecies")]),
    states: [spawn("ZxSpeciesVictim", 48, 0, 0, "SXF_NOCHECKPOSITION|SXF_ISTARGET"), "TNT1 A 1", "TNT1 A 0 A_DamageTarget(5)", "TNT1 A 10", "Goto Passed"] },
  { id: "forceinfighting", what: "+FORCEINFIGHTING turns on its attacker through NOINFIGHTING", verdictBy: "ZxForceVictim", props: ["+ISMONSTER", "+SHOOTABLE"],
    defs: actorDef("ZxForceVictim", ["+ISMONSTER", "+SHOOTABLE", "+NOGRAVITY", "Health 1000", "PainChance 0", "+NOINFIGHTING", "+FORCEINFIGHTING"],
      ["TNT1 A -1", "Stop", "See:", ...verdictFrom("pass", "forceinfighting")]),
    states: [spawn("ZxForceVictim", 48, 0, 0, "SXF_NOCHECKPOSITION|SXF_ISTARGET"), "TNT1 A 1", "TNT1 A 0 A_DamageTarget(5)", "TNT1 A -1", "Stop"] },
  { id: "smashable", what: "+SMASHABLE dies landing", verdictBy: "ZxSmash",
    defs: actorDef("ZxSmash", ["Health 10", "+SHOOTABLE", "+SMASHABLE", "Radius 8", "Height 8"], ["TNT1 A -1", "Stop", "Death:", ...verdictFrom("pass", "smashable")]),
    states: [spawn("ZxSmash", 0, 0, 64), "TNT1 A -1", "Stop"] },
  // [Doruk-Aksoy] A slide of 2 a tic: friction leaves a plain actor about 0.5 after 14 tics, +NOFRICTION all of it.
  { id: "nofriction", what: "+NOFRICTION keeps a slide's speed on the floor", verdictBy: "ZxNoFriction",
    defs: actorDef("ZxNoFriction", ["Radius 8", "Height 16", "+NOFRICTION"],
      ["TNT1 A 14", 'TNT1 A 0 A_JumpIf(abs(velx) > 1.99, "Right")', ...verdictFrom("fail", "nofriction"), "Right:", ...verdictFrom("pass", "nofriction")]),
    states: ['TNT1 A 0 A_SpawnItemEx("ZxNoFriction", 24, 0, 0, 2, 0, 0, 0, SXF_NOCHECKPOSITION)', "TNT1 A -1", "Stop"] },
  { id: "friction", what: "and a plain actor's slide slows", verdictBy: "ZxFriction",
    defs: actorDef("ZxFriction", ["Radius 8", "Height 16"],
      ["TNT1 A 14", 'TNT1 A 0 A_JumpIf(abs(velx) < 1, "Right")', ...verdictFrom("fail", "friction"), "Right:", ...verdictFrom("pass", "friction")]),
    states: ['TNT1 A 0 A_SpawnItemEx("ZxFriction", 24, 0, 0, 2, 0, 0, 0, SXF_NOCHECKPOSITION)', "TNT1 A -1", "Stop"] },
  // [Doruk-Aksoy] Thrown down at 30 a tic from 128, past the 23 that hurts, which kills a monster outright on a map without propermonsterfallingdamage.
  { id: "falldamage", what: "+FALLDAMAGE kills a monster's hard landing where the map gives monsters none", verdictBy: "ZxFaller",
    defs: actorDef("ZxFaller", ["Monster", "-COUNTKILL", "Health 1000", "+FALLDAMAGE", "Radius 8", "Height 16"], ["TNT1 A -1", "Stop", "Death:", ...verdictFrom("pass", "falldamage")]),
    states: ['TNT1 A 0 A_SpawnItemEx("ZxFaller", 0, 0, 128, 0, 0, -30, 0, SXF_NOCHECKPOSITION)', "TNT1 A -1", "Stop"] },
  { id: "nofalldamage", what: "and a plain monster lands unhurt", defs: actorDef("ZxPlainFaller", ["Monster", "-COUNTKILL", "Health 1000", "Radius 8", "Height 16"], ["TNT1 A -1", "Stop", "Death:", "TNT1 A -1", "Stop"]),
    states: [`TNT1 A 0 A_SpawnItemEx("ZxPlainFaller", 0, 0, 128, 0, 0, -30, 0, ${asTracer})`, "TNT1 A 20", ...hurt("AAPTR_TRACER", "Failed"), "Goto Passed"] },
  { id: "ispuff", what: "a hitscan's puff carries +ISPUFF", verdictBy: "ZxIsPuff",
    defs: actorDef("ZxIsPuff", ["+ALWAYSPUFF", "+NOGRAVITY"],
      ["TNT1 A 1", 'TNT1 A 0 A_CheckFlag("ISPUFF", "Right")', ...verdictFrom("fail", "ispuff"), "Right:", ...verdictFrom("pass", "ispuff")]),
    states: ['TNT1 A 0 A_CustomBulletAttack(0, 0, 1, 0, "ZxIsPuff", 32, CBAF_AIMFACING|CBAF_NORANDOM)', "TNT1 A -1", "Stop"] },
  // [Doruk-Aksoy] A spectral puff against a spectral target of no side was skipped as a spectral inflictor before uzdoom@d61ec172.
  { id: "spectralpuff", what: "a +SPECTRAL puff hurts a +SPECTRAL target", defs: actorDef("ZxSpectralPuff", ["+PUFFONACTORS", "+SPECTRAL", "+NOGRAVITY"]) + bfgTarget("ZxSpectralTarget", ["+SPECTRAL"]),
    states: [spawn("ZxSpectralTarget", 48, 0, 0, asTracer), "TNT1 A 1", 'TNT1 A 0 A_CustomBulletAttack(0, 0, 1, 5, "ZxSpectralPuff", 128, CBAF_AIMFACING|CBAF_NORANDOM)',
      "TNT1 A 2", ...hurt("AAPTR_TRACER", "Passed")] },
  { id: "noautooffskullfly", what: "+NOAUTOOFFSKULLFLY keeps a charge on at rest", props: ["+SKULLFLY", "+NOAUTOOFFSKULLFLY"],
    states: ["TNT1 A 3", 'TNT1 A 0 A_CheckFlag("SKULLFLY", "Passed")'] },
  // [Doruk-Aksoy] A user variable tells the second pass through Spawn, where a slam that goes idle lands, from the first; the charge starts with its velocity, since one at rest turns itself off.
  { id: "retargetslam", what: "+RETARGETAFTERSLAM goes idle, not to See, after a slam", vars: ["var int user_slammed;"], defs: solidBox("ZxSlamWall"),
    props: ["+SOLID", "+RETARGETAFTERSLAM", "Radius 8", "Height 16"],
    states: ["TNT1 A 0 A_JumpIf(user_slammed == 1, \"Passed\")", 'TNT1 A 0 A_SetUserVar("user_slammed", 1)', spawn("ZxSlamWall", 48, 0, 0),
      'TNT1 A 0 A_ChangeFlag("SKULLFLY", true)', "TNT1 A 0 A_ChangeVelocity(8, 0, 0, CVF_REPLACE|CVF_RELATIVE)", "TNT1 A 20", "Goto Failed", "See:", "Goto Failed"] },
  { id: "slamstate", what: "a charger's own Slam state after a slam", props: ["+SOLID", "Radius 8", "Height 16"], defs: solidBox("ZxSlamWall2"),
    states: [spawn("ZxSlamWall2", 48, 0, 0), 'TNT1 A 0 A_ChangeFlag("SKULLFLY", true)', "TNT1 A 0 A_ChangeVelocity(8, 0, 0, CVF_REPLACE|CVF_RELATIVE)", "TNT1 A 20",
      "Goto Failed", "Slam:", "Goto Passed"] },
  { id: "onlyslamsolid", what: "+ONLYSLAMSOLID charges through what is neither solid nor shootable", props: ["+SOLID", "+ONLYSLAMSOLID", "Radius 8", "Height 16"],
    defs: actorDef("ZxSlamPickup", ["+SPECIAL", "+NOGRAVITY", "Radius 16", "Height 16"]),
    states: [pointAt("ZxSlamPickup", 40, 0, 0), 'TNT1 A 0 A_ChangeFlag("SKULLFLY", true)', "TNT1 A 0 A_ChangeVelocity(8, 0, 0, CVF_REPLACE|CVF_RELATIVE)", "TNT1 A 16", jumpIf("GetDistance(false) > 60")] },
  // [Doruk-Aksoy] Only a trail whose target is the check gives a verdict, since one may spawn before the projectile has its shooter.
  { id: "getowner", what: "+GETOWNER gives a fast projectile's trail its shooter as target", verdictBy: "ZxOwnerTrail",
    defs: actorDef("ZxFastShot : FastProjectile", ["Radius 2", "Height 2", "Speed 30", "Damage 0", 'MissileType "ZxOwnerTrail"', "+GETOWNER"], ["TNT1 A 3", "Stop"])
      + actorDef("ZxOwnerTrail", ["+NOINTERACTION"], ["TNT1 A 1", 'TNT1 A 0 A_JumpIf(CheckClass("ZxChk_getowner", AAPTR_TARGET), "Yes")', "Stop",
        "Yes:", ...verdictFrom("pass", "getowner")]),
    states: ['TNT1 A 0 A_CustomMissile("ZxFastShot", 8, 0, 0, CMF_AIMDIRECTION)', "TNT1 A -1", "Stop"] },
  // [Doruk-Aksoy] The bouncers outlive a check only by dying (Death) or by a state that checks them; one that just bounces runs out and leaves no marker.
  { id: "nobounceshootable", what: "+DONTBOUNCEONSHOOTABLES explodes on a shootable actor", verdictBy: "ZxNoShootBounce",
    defs: actorDef("ZxNoShootBounce", ["Projectile", 'BounceType "Doom"', "+DONTBOUNCEONSHOOTABLES", "Radius 4", "Height 4", "Damage 1"], ["TNT1 A 20", "Stop", "Death:", ...verdictFrom("pass", "nobounceshootable")])
      + actorDef("ZxBounceTarget", ["+SHOOTABLE", "+SOLID", "+NOGRAVITY", "Health 1000", "PainChance 0", "Radius 16", "Height 56"]),
    states: [spawn("ZxBounceTarget", 64, 0, 0), 'TNT1 A 0 A_SpawnItemEx("ZxNoShootBounce", 16, 0, 16, 8, 0, 0, 0, SXF_NOCHECKPOSITION)', "TNT1 A -1", "Stop"] },
  { id: "keepbounceangle", what: "+KEEPBOUNCEANGLE keeps its yaw bouncing off an actor", verdictBy: "ZxKeepAngle",
    defs: actorDef("ZxKeepAngle", ["Projectile", 'BounceType "Doom"', "+KEEPBOUNCEANGLE", "Radius 4", "Height 4", "Damage 0"],
      ["TNT1 A 8", 'TNT1 A 0 A_JumpIf(abs(angle) < 1 || angle > 359, "Yes")', "Stop", "Yes:", ...verdictFrom("pass", "keepbounceangle")]) + solidBox("ZxKeepBox"),
    states: [spawn("ZxKeepBox", 48, 0, 0), 'TNT1 A 0 A_SpawnItemEx("ZxKeepAngle", 8, 0, 16, 8, 0, 0, 0, SXF_NOCHECKPOSITION)', "TNT1 A -1", "Stop"] },
  // [Doruk-Aksoy] UZDoom's pitch is signed (up negative) and ours reads as an angle, so either form of "up" passes.
  { id: "bouncepitch", what: "+BOUNCEMODIFIESPITCH points along its velocity after a floor bounce", verdictBy: "ZxPitchBounce",
    defs: actorDef("ZxPitchBounce", ["Projectile", 'BounceType "Hexen"', "+BOUNCEMODIFIESPITCH", "BounceFactor 1", "Radius 4", "Height 4", "Damage 0"],
      ["TNT1 A 14", 'TNT1 A 0 A_JumpIf(pitch < -10 || (pitch > 270 && pitch < 350), "Yes")', "Stop", "Yes:", ...verdictFrom("pass", "bouncepitch")]),
    states: ['TNT1 A 0 A_SpawnItemEx("ZxPitchBounce", 16, 0, 32, 4, 0, -4, 0, SXF_NOCHECKPOSITION)', "TNT1 A -1", "Stop"] },
  // [Doruk-Aksoy] Not a missile, since ours already removes a bouncing missile on a sky floor, so an MBF bouncer (Grenade), the one kind of non-missile both engines bounce; the check holds it as its target and sees it gone.
  { id: "nobouncesky", what: "+DONTBOUNCEONSKY vanishes on a sky floor", sky: true,
    defs: actorDef("ZxSkyBouncer", ['BounceType "Grenade"', "+DONTBOUNCEONSKY", "BounceFactor 1", "Radius 4", "Height 4"]),
    states: [spawn("ZxSkyBouncer", 80, 0, 48, "SXF_NOCHECKPOSITION|SXF_ISTARGET"), "TNT1 A 35", jumpIf("IsPointerEqual(AAPTR_TARGET, AAPTR_NULL)")] },
  { id: "transnone", what: 'A_SetTranslation("None") clears the translation', props: ['Translation "Ice"'], translation: "none",
    states: ['TNT1 A 0 A_SetTranslation("None")', "Goto Passed"] },
  { id: "transreset", what: "A_fua_ResetTranslation restores the class's", props: ['Translation "Ice"'], translation: "class", fua: true,
    defs: actorDef("ZxTransTwin", ['Translation "Ice"']),
    states: [spawn("ZxTransTwin", 0, 32, 0), 'TNT1 A 0 A_SetTranslation("None")', "TNT1 A 0 A_fua_ResetTranslation", "Goto Passed"] },
  // [Doruk-Aksoy] Facing north, every player start is behind it, so only a look all around finds a player; going idle re-enters Spawn.
  { id: "chasedontlook", what: "A_Chase's CHF_DONTLOOKALLAROUND goes idle with the players behind", vars: ["var int user_seen;"],
    states: ['TNT1 A 0 A_JumpIf(user_seen == 1, "Passed")', 'TNT1 A 0 A_SetUserVar("user_seen", 1)', "TNT1 A 0 A_SetAngle(90)",
      ...chaseTics(6, "CHF_DONTMOVE|CHF_DONTLOOKALLAROUND"), "Goto Failed"] },
  { id: "chasedontidle", what: "A_Chase's CHF_DONTIDLE wanders rather than going idle", vars: ["var int user_seen;"],
    states: ['TNT1 A 0 A_JumpIf(user_seen == 1, "Failed")', 'TNT1 A 0 A_SetUserVar("user_seen", 1)', "TNT1 A 0 A_SetAngle(90)",
      ...chaseTics(6, "CHF_DONTMOVE|CHF_DONTLOOKALLAROUND|CHF_DONTIDLE"), jumpIf("IsPointerEqual(AAPTR_TARGET, AAPTR_NULL)")] },
  // [Doruk-Aksoy] The target to its side, since a new chase direction is never the reverse of the east it starts with.
  { id: "chasenodirturn", what: "A_Chase's CHF_NODIRECTIONTURN walks at its target without facing it", props: ["Speed 8"],
    defs: actorDef("ZxChaseMark", TARGET_PROPS),
    states: [spawn("ZxChaseMark", 0, 96, 0, "SXF_NOCHECKPOSITION|SXF_ISTARGET"), ...chaseTics(8, "CHF_NODIRECTIONTURN"),
      jumpIf(all("(abs(angle) < 1 || angle > 359)", "GetDistance(false) < 90"))] },
  { id: "wandernodirturn", what: "A_Wander's CHF_NODIRECTIONTURN", props: ["Speed 8", "ReactionTime 0"],
    states: [...Array(8).fill("TNT1 A 1 A_Wander(CHF_NODIRECTIONTURN)"), jumpIf("abs(angle) < 1 || angle > 359")] },
  { id: "thrustz", what: "A_RadiusThrust's RTF_THRUSTZ lifts", verdictBy: "ZxLiftTarget", defs: blastTarget("ZxLiftTarget", "thrustz", "velz > 0"),
    states: [spawn("ZxLiftTarget", 32, 0, 0), "TNT1 A 1", "TNT1 A 0 A_RadiusThrust(128, 96, RTF_NOTMISSILE|RTF_THRUSTZ)", "TNT1 A -1", "Stop"] },
  { id: "thrustless", what: "A_Explode's XF_THRUSTLESS hurts without a push", verdictBy: "ZxStillTarget",
    defs: blastTarget("ZxStillTarget", "thrustless", "health < 1000 && velx == 0 && vely == 0", "fail"),
    states: [spawn("ZxStillTarget", 32, 0, 0), "TNT1 A 1", "TNT1 A 0 A_Explode(64, 96, XF_THRUSTLESS|XF_NOSPLASH)", "TNT1 A -1", "Stop"] },
  // [Doruk-Aksoy] 48 east and 48 north: 40 off by the square box (60 damage), 68 straight (32 damage).
  { id: "circular", what: "A_Explode's XF_CIRCULAR falls off with the straight distance", verdictBy: "ZxRoundTarget",
    defs: blastTarget("ZxRoundTarget", "circular", "health > 960 && health < 980", "fail"),
    states: [spawn("ZxRoundTarget", 48, 48, 0), "TNT1 A 1", "TNT1 A 0 A_Explode(100, 100, XF_CIRCULAR|XF_NOSPLASH)", "TNT1 A -1", "Stop"] },
  { id: "circularthrust", what: "A_RadiusThrust's RTF_CIRCULARTHRUST pushes from the blast's centre, up too", verdictBy: "ZxRoundPush",
    defs: blastTarget("ZxRoundPush", "circularthrust", "velz > 0"),
    states: [spawn("ZxRoundPush", 32, 0, 48), "TNT1 A 1", "TNT1 A 0 A_RadiusThrust(128, 96, RTF_NOTMISSILE|RTF_CIRCULARTHRUST)", "TNT1 A -1", "Stop"] },
  { id: "noallies", what: "A_Explode's XF_NOALLIES spares the source's friends", props: ["+FRIENDLY"],
    defs: actorDef("ZxAlly", ["+FRIENDLY", ...TARGET_PROPS]) + actorDef("ZxFoe", TARGET_PROPS),
    states: [spawn("ZxAlly", 40, 0, 0, "SXF_NOCHECKPOSITION|SXF_ISMASTER"), spawn("ZxFoe", 0, 40, 0, "SXF_NOCHECKPOSITION|SXF_ISTRACER"), "TNT1 A 1",
      "TNT1 A 0 A_Explode(40, 96, XF_NOTMISSILE|XF_NOALLIES|XF_NOSPLASH|XF_THRUSTLESS)", "TNT1 A 1",
      'TNT1 A 0 A_JumpIfHealthLower(1000, "Failed", AAPTR_MASTER)', 'TNT1 A 0 A_JumpIfHealthLower(1000, "Passed", AAPTR_TRACER)'] },
  { id: "thrustspecies", what: "A_RadiusThrust's species pushes that species alone", verdictBy: "ZxPushSpecies",
    defs: blastTarget("ZxPushSpecies", "thrustspecies", "velx > 0", "nothing", ['Species "ZxPushMe"'])
      + blastTarget("ZxPushOther", "thrustspecies", "velx == 0 && vely == 0", "only"),
    states: [spawn("ZxPushSpecies", 32, 0, 0), spawn("ZxPushOther", 0, 32, 0), "TNT1 A 1", 'TNT1 A 0 A_RadiusThrust(128, 96, RTF_NOTMISSILE, 0, "ZxPushMe")',
      "TNT1 A -1", "Stop"] },
  { id: "dontthrust", what: "+DONTTHRUST takes no blast's push", verdictBy: "ZxNoPush",
    defs: blastTarget("ZxNoPush", "dontthrust", "velx == 0 && vely == 0", "fail", ["+DONTTHRUST"]),
    states: [spawn("ZxNoPush", 32, 0, 0), "TNT1 A 1", "TNT1 A 0 A_RadiusThrust(128, 96, RTF_NOTMISSILE)", "TNT1 A -1", "Stop"] },
  { id: "raisefriend", what: "A_RaiseChildren's RF_TRANSFERFRIENDLINESS", verdictBy: "ZxRaiseChild", props: ["+FRIENDLY"],
    defs: raiseChild("ZxRaiseChild", ['TNT1 A 0 A_CheckFlag("FRIENDLY", "Yes")', ...verdictFrom("fail", "raisefriend"), "Yes:", ...verdictFrom("pass", "raisefriend")]),
    states: [spawn("ZxRaiseChild", 48, 0, 0, "SXF_NOCHECKPOSITION|SXF_SETMASTER"), "TNT1 A 1", "TNT1 A 0 A_KillChildren", "TNT1 A 2",
      "TNT1 A 0 A_RaiseChildren(RF_TRANSFERFRIENDLINESS)", "TNT1 A -1", "Stop"] },
  { id: "raisenocheck", what: "A_RaiseChildren's RF_NOCHECKPOSITION raises under a blocker", verdictBy: "ZxRaiseUnder",
    defs: raiseChild("ZxRaiseUnder", verdictFrom("pass", "raisenocheck")) + solidBox("ZxRaiseLid"),
    states: [spawn("ZxRaiseUnder", 48, 0, 0, "SXF_NOCHECKPOSITION|SXF_SETMASTER"), "TNT1 A 1", "TNT1 A 0 A_KillChildren", "TNT1 A 2", spawn("ZxRaiseLid", 48, 0, 0),
      "TNT1 A 0 A_RaiseChildren(RF_NOCHECKPOSITION)", "TNT1 A -1", "Stop"] },
  { id: "raiseself", what: "A_RaiseSelf", props: ["Health 10", "+SHOOTABLE"],
    states: ["TNT1 A 0 A_Die", "TNT1 A -1", "Stop", "Death:", "TNT1 A -1 A_RaiseSelf", "Stop", "Raise:", "Goto Passed"] },
  // [Doruk-Aksoy] Its twin drops with A_NoBlocking's default, so the count is known to see a drop.
  { id: "noblockdrop", what: "A_NoBlocking(false) drops nothing, and its default still drops", props: ["Health 10", "+SHOOTABLE", 'DropItem "ZxDropNone"'],
    defs: dummy("ZxDropNone") + dummy("ZxDropKept") + actorDef("ZxDropTwin", ["Health 10", "+SHOOTABLE", "+NOGRAVITY", 'DropItem "ZxDropKept"'],
      ["TNT1 A 1", "TNT1 A 0 A_Die", "TNT1 A -1", "Stop", "Death:", "TNT1 A 0 A_NoBlocking", "TNT1 A -1", "Stop"]),
    states: [spawn("ZxDropTwin", 0, 48, 0), "TNT1 A 0 A_Die", "TNT1 A -1", "Stop", "Death:", "TNT1 A 0 A_NoBlocking(false)", "TNT1 A 2",
      jumpIf(all('CountProximity("ZxDropNone", 96) == 0', 'CountProximity("ZxDropKept", 96) == 1'))] },
  { id: "givefilter", what: "A_RadiusGive's filter class", defs: giftDefs("givefilter", [["ZxGiveA"], ["ZxGiveB"]]),
    states: [spawn("ZxGiveA", 32, 0, 0, asMaster), spawn("ZxGiveB", 0, 32, 0, asTracer), "TNT1 A 1", radiusGive("givefilter", "RGF_MONSTERS", ', "ZxGiveA"'),
      jumpIf(all(`${got("givefilter", "AAPTR_MASTER")} == 1`, `${got("givefilter", "AAPTR_TRACER")} == 0`))] },
  { id: "giveexspecies", what: "A_RadiusGive's RGF_EXSPECIES gives to every species but one", defs: giftDefs("giveexspecies", [["ZxGiveC", ['Species "ZxKeep"']], ["ZxGiveD"]]),
    states: [spawn("ZxGiveC", 32, 0, 0, asMaster), spawn("ZxGiveD", 0, 32, 0, asTracer), "TNT1 A 1",
      radiusGive("giveexspecies", "RGF_MONSTERS|RGF_EXSPECIES", ', "None", "ZxKeep"'),
      jumpIf(all(`${got("giveexspecies", "AAPTR_MASTER")} == 0`, `${got("giveexspecies", "AAPTR_TRACER")} == 1`))] },
  { id: "giveeither", what: "A_RadiusGive's RGF_EITHER takes the filter or the species", defs: giftDefs("giveeither", [["ZxGiveE"], ["ZxGiveF", ['Species "ZxOther"']], ["ZxGiveG"]]),
    states: [spawn("ZxGiveE", 32, 0, 0, asMaster), spawn("ZxGiveF", 0, 32, 0, asTracer), spawn("ZxGiveG", 0, -32, 0, asTarget), "TNT1 A 1",
      radiusGive("giveeither", "RGF_MONSTERS|RGF_EITHER", ', "ZxGiveE", "ZxOther"'),
      jumpIf(all(`${got("giveeither", "AAPTR_MASTER")} == 1`, `${got("giveeither", "AAPTR_TRACER")} == 1`, `${got("giveeither", "AAPTR_TARGET")} == 0`))] },
  { id: "givemindist", what: "A_RadiusGive's mindist", defs: giftDefs("givemindist", [["ZxGiveH"], ["ZxGiveI"]]),
    states: [spawn("ZxGiveH", 32, 0, 0, asMaster), spawn("ZxGiveI", 0, 80, 0, asTracer), "TNT1 A 1", radiusGive("givemindist", "RGF_MONSTERS", ', "None", "None", 56'),
      jumpIf(all(`${got("givemindist", "AAPTR_MASTER")} == 0`, `${got("givemindist", "AAPTR_TRACER")} == 1`))] },
  { id: "givelimit", what: "A_RadiusGive's limit", defs: giftDefs("givelimit", [["ZxGiveJ"], ["ZxGiveK"]]),
    states: [spawn("ZxGiveJ", 32, 0, 0, asMaster), spawn("ZxGiveK", 0, 32, 0, asTracer), "TNT1 A 1", radiusGive("givelimit", "RGF_MONSTERS", ', "None", "None", 0, 1'),
      jumpIf(`${got("givelimit", "AAPTR_MASTER")} + ${got("givelimit", "AAPTR_TRACER")} == 1`)] },
  { id: "givecorpse", what: "A_RadiusGive's RGF_CORPSES alone reaches a dead monster", defs: giftDefs("givecorpse", [["ZxGiveL"]]),
    states: [spawn("ZxGiveL", 32, 0, 0, asMaster), "TNT1 A 1", "TNT1 A 0 A_KillMaster", "TNT1 A 1", radiusGive("givecorpse", "RGF_CORPSES"),
      jumpIf(`${got("givecorpse", "AAPTR_MASTER")} == 1`)] },
  { id: "givekilled", what: "A_RadiusGive's RGF_KILLED", defs: giftDefs("givekilled", [["ZxGiveM"]]),
    states: [spawn("ZxGiveM", 32, 0, 0, asMaster), "TNT1 A 1", "TNT1 A 0 A_KillMaster", "TNT1 A 1", radiusGive("givekilled", "RGF_KILLED"),
      jumpIf(`${got("givekilled", "AAPTR_MASTER")} == 1`)] },
  { id: "giveinclusive", what: "A_RadiusGive's RGF_INCLUSIVE lets a pointer through when another isn't excluded", defs: giftDefs("giveinclusive", [["ZxGiveN"]]),
    states: [spawn("ZxGiveN", 32, 0, 0, "SXF_NOCHECKPOSITION|SXF_ISTARGET|SXF_ISTRACER"), "TNT1 A 1", radiusGive("giveinclusive", "RGF_MONSTERS|RGF_NOTARGET|RGF_INCLUSIVE"),
      jumpIf(`${got("giveinclusive", "AAPTR_TARGET")} == 1`)] },
  { id: "giveself", what: "A_RadiusGive's RGF_GIVESELF gives to a caller of no kind", defs: giftDefs("giveself"),
    states: [radiusGive("giveself", "RGF_GIVESELF"), jumpIf(`${got("giveself", "AAPTR_DEFAULT")} == 1`)] },
  { id: "giveitems", what: "A_RadiusGive's RGF_ITEMS gives to an item on the floor", defs: giftDefs("giveitems") + actorDef("ZxGiveItem : Inventory", ["+NOGRAVITY"]),
    states: [spawn("ZxGiveItem", 32, 0, 0, asMaster), "TNT1 A 1", radiusGive("giveitems", "RGF_ITEMS"), jumpIf(`${got("giveitems", "AAPTR_MASTER")} == 1`)] },
  // [Doruk-Aksoy] Facing east with its tracer south: 45 turns it to 315, then 90 would pass 270 so it stops there (UZDoom keeps -45 and -90 unwrapped).
  { id: "tracer2", what: "A_Tracer2's traceang, and its stop on the exact angle", props: ["Speed 1"], defs: dummy("ZxTraceMark"),
    states: [spawn("ZxTraceMark", 0, 64, 0, asTracer), "TNT1 A 0 A_Tracer2(45)", 'TNT1 A 0 A_JumpIf(!(abs(angle - 315) < 0.01 || abs(angle + 45) < 0.01), "Failed")',
      "TNT1 A 0 A_Tracer2(90)", "TNT1 A 0 A_Stop", jumpIf("abs(angle - 270) < 0.01 || abs(angle + 90) < 0.01")] },
  // [Doruk-Aksoy] The shooter fires from 32 behind: its kin 32 ahead is spared through +MTHRUSPECIES, while one of another species beside it is hit.
  { id: "bfgspecies", what: "A_BFGSpray's +MTHRUSPECIES spares the shooter's species, not the spray's", defs: dummy("ZxBfgSpray", ["+MTHRUSPECIES"])
      + bfgTarget("ZxBfgShooter", ['Species "ZxBfgKin"']) + bfgTarget("ZxBfgKin", ['Species "ZxBfgKin"']) + bfgTarget("ZxBfgOther"),
    states: [spawn("ZxBfgShooter", -32, 0, 0, asTarget), spawn("ZxBfgKin", 32, 0, 0, asMaster), spawn("ZxBfgOther", 32, -32, 0, asTracer), "TNT1 A 1",
      bfgSpray("ZxBfgSpray"), ...hurt("AAPTR_MASTER", "Failed"), ...hurt("AAPTR_TRACER", "Passed")] },
  // [Doruk-Aksoy] The shooter stands 120 behind, out of the spray's 100 reach, so only rays from the missile reach the target 48 ahead.
  { id: "bfgorigin", what: "A_BFGSpray's BFGF_MISSILEORIGIN fires the rays from the missile", defs: dummy("ZxBfgPlain") + bfgTarget("ZxBfgFarShooter") + bfgTarget("ZxBfgAhead"),
    states: [spawn("ZxBfgFarShooter", -120, 0, 0, asTarget), spawn("ZxBfgAhead", 48, 0, 0, asMaster), "TNT1 A 1", bfgSpray("ZxBfgPlain", "0"), ...hurt("AAPTR_MASTER", "Failed"),
      bfgSpray("ZxBfgPlain", "BFGF_MISSILEORIGIN"), ...hurt("AAPTR_MASTER", "Passed")] },
  { id: "bfghurtsource", what: "A_BFGSpray's BFGF_HURTSOURCE lets the missile's rays hit its shooter", defs: dummy("ZxBfgPlain2") + bfgTarget("ZxBfgFrontShooter"),
    states: [spawn("ZxBfgFrontShooter", 48, 0, 0, asTarget), "TNT1 A 1", bfgSpray("ZxBfgPlain2", "BFGF_MISSILEORIGIN"), ...hurt("AAPTR_TARGET", "Failed"),
      bfgSpray("ZxBfgPlain2", "BFGF_MISSILEORIGIN|BFGF_HURTSOURCE"), ...hurt("AAPTR_TARGET", "Passed")] },
  // [Doruk-Aksoy] The mark's near side is 56 off, past a minrange of 48, until the line starts 32 further forward.
  { id: "checklofforward", what: "A_CheckLOF's offsetforward", defs: actorDef("ZxLofMark", TARGET_PROPS),
    states: [spawn("ZxLofMark", 64, 0, 0, asTarget), "TNT1 A 1", 'TNT1 A 0 A_CheckLOF("Seen", 0, 0, 48)', "Goto Failed", "Seen:",
      'TNT1 A 0 A_CheckLOF("Failed", 0, 0, 48, 0, 0, 0, 0, AAPTR_DEFAULT, 32)', "Goto Passed"] },
  { id: "setinventory", what: "A_SetInventory gives, takes, caps at the most, passes it with beyondMax, and sets another's", defs: actorDef("ZxSetTok : Inventory", ["Inventory.MaxAmount 10"])
      + actorDef("ZxSetHolder", TARGET_PROPS),
    states: [spawn("ZxSetHolder", 32, 0, 0, asMaster), ...[[5, "", 5], [2, "", 2], [25, "", 10], [25, ", AAPTR_DEFAULT, true", 25], [0, "", 0]].flatMap(([amount, rest, want]) =>
      [`TNT1 A 0 A_SetInventory("ZxSetTok", ${amount}${rest})`, need(`CountInv("ZxSetTok") == ${want}`)]),
      'TNT1 A 0 A_SetInventory("ZxSetTok", 4, AAPTR_MASTER)', jumpIf('CountInv("ZxSetTok", AAPTR_MASTER) == 4 && CountInv("ZxSetTok") == 0')] },
  // [Doruk-Aksoy] Of 10 held, an amount of 3 drops 3, none drops one, and 40 drops the rest.
  { id: "dropamount", what: "A_DropInventory drops its amount, one without one, and no more than is held", defs: actorDef("ZxDropTok : Inventory", ["Inventory.MaxAmount 10"]),
    states: ['TNT1 A 0 A_GiveInventory("ZxDropTok", 10)', ...[[", 3", 7], ["", 6], [", 40", 0]].flatMap(([amount, want]) =>
      [`TNT1 A 0 A_DropInventory("ZxDropTok"${amount})`, need(`CountInv("ZxDropTok") == ${want}`)]), "Goto Passed"] },
  // [Doruk-Aksoy] 32 off: a reach of 32 spares the target, then 128 takes 128 less its quarter, 96, with a flash on it.
  { id: "radiusdamageself", what: "A_RadiusDamageSelf falls off with the shooter's distance and flashes on them", defs: bfgTarget("ZxRdsVictim") + dummy("ZxRdsFlash"),
    states: [spawn("ZxRdsVictim", 32, 0, 0, asTarget), "TNT1 A 1", "TNT1 A 0 A_RadiusDamageSelf(128, 32)", ...hurt("AAPTR_TARGET", "Failed"),
      'TNT1 A 0 A_RadiusDamageSelf(128, 128, 0, "ZxRdsFlash")', 'TNT1 A 0 A_JumpIfHealthLower(904, "Failed", AAPTR_TARGET)',
      'TNT1 A 0 A_JumpIfHealthLower(905, "Hurt96", AAPTR_TARGET)', "Goto Failed", "Hurt96:", jumpIf('CountProximity("ZxRdsFlash", 64) == 1')] },
  // [Doruk-Aksoy] Turned to face west, a skull shot at 90 lands north on the mark (46 off: 4 and half again both radii) only if the angle is absolute.
  { id: "painshootskull", what: "A_PainShootSkull shoots at an absolute angle", verdictBy: "ZxSkull", defs: dummy("ZxSkullMark")
      + actorDef("ZxSkull", ["+NOGRAVITY", "Radius 8", "Height 8"], ["TNT1 A 1", 'TNT1 A 0 A_JumpIf(CountProximity("ZxSkullMark", 16) == 1, "North")',
        ...verdictFrom("fail", "painshootskull"), "North:", ...verdictFrom("pass", "painshootskull")]),
    states: [spawn("ZxSkullMark", 0, -46, 8), "TNT1 A 0 A_SetAngle(180)", 'TNT1 A 0 A_PainShootSkull("ZxSkull", 90, PAF_NOSKULLATTACK)', "TNT1 A -1", "Stop"] },
  // [Doruk-Aksoy] With no speed the caller reaches for corpses at its own spot, where its dead child lies.
  { id: "checkforresurrection", what: "A_CheckForResurrection raises a corpse in reach and enters the caller's Heal state", defs: raiseChild("ZxResCorpse", ["TNT1 A -1", "Stop"]),
    states: [spawn("ZxResCorpse", 8, 0, 0, "SXF_NOCHECKPOSITION|SXF_SETMASTER"), "TNT1 A 1", "TNT1 A 0 A_KillChildren", "TNT1 A 2",
      "TNT1 A 0 A_CheckForResurrection", "Goto Failed", "Heal:", "Goto Passed"] },
  // [Doruk-Aksoy] A marine out of melee reach of its target, ignoring its missile, stops firing at the label it names.
  { id: "mrefire", what: "A_M_Refire's jump state", verdictBy: "ZxRefireMarine", defs: actorDef("ZxRefireMark", TARGET_PROPS)
      + actorDef("ZxRefireMarine : ScriptedMarine", ["+NOGRAVITY", "-SOLID", "-COUNTKILL"], ["TNT1 A 2", spawn("ZxRefireMark", 128, 0, 0, asTarget),
        'TNT1 A 0 A_M_Refire(true, "Stopped")', ...verdictFrom("fail", "mrefire"), "Stopped:", ...verdictFrom("pass", "mrefire")]),
    states: [spawn("ZxRefireMarine", 0, 64, 0), "TNT1 A -1", "Stop"] },
  // [Doruk-Aksoy] Its own threshold and default first, then its master's two, which the master judges.
  { id: "chasethreshold", what: "A_SetChaseThreshold sets the threshold, floors a negative one, sets the default with def, and sets another's", verdictBy: "ZxChaseHolder",
    defs: actorDef("ZxChaseHolder", ["+NOGRAVITY", "+NOINTERACTION"], ["TNT1 A 3", 'TNT1 A 0 A_JumpIf(defthreshold == 30 && threshold == 12, "Set")',
      ...verdictFrom("fail", "chasethreshold"), "Set:", ...verdictFrom("pass", "chasethreshold")]),
    states: [need("defthreshold == 100"), "TNT1 A 0 A_SetChaseThreshold(40)", need("threshold == 40"), "TNT1 A 0 A_SetChaseThreshold(-5)", need("threshold == 0"),
      "TNT1 A 0 A_SetChaseThreshold(55, true)", need("defthreshold == 55 && threshold == 0"), spawn("ZxChaseHolder", 32, 0, 0, asMaster),
      "TNT1 A 0 A_SetChaseThreshold(30, true, AAPTR_MASTER)", "TNT1 A 0 A_SetChaseThreshold(12, false, AAPTR_MASTER)", "TNT1 A -1", "Stop"] },
  // [Doruk-Aksoy] The beast it turns into passes; a monster left unmorphed goes on to fail.
  { id: "morphmonster", what: "A_Morph turns a monster into its morphed class", verdictBy: "ZxBeast",
    defs: actorDef("ZxBeast : MorphedMonster", ["+NOGRAVITY", "-SOLID", "-COUNTKILL"], ["TNT1 A 1", ...verdictFrom("pass", "morphmonster")])
      + actorDef("ZxMorphee", ["+ISMONSTER", "+NOGRAVITY", "-SOLID", "Health 100", "Radius 8", "Height 16"],
        ["TNT1 A 2", 'TNT1 A 0 A_Morph("ZxBeast")', "TNT1 A 5", ...verdictFrom("fail", "morphmonster")]),
    states: [spawn("ZxMorphee", 0, 64, 0), "TNT1 A -1", "Stop"] },
  // [Doruk-Aksoy] A tic after the toss the gib has risen at most 15 from 40, where the default 24 leaves it below.
  { id: "tossgib", what: "A_TossGib tosses a gib of the class and height it names", verdictBy: "ZxGib",
    defs: actorDef("ZxGib", ["+NOGRAVITY", "-SOLID", "Radius 2", "Height 2"], ["TNT1 A 1", 'TNT1 A 0 A_JumpIf(z >= 40 && z <= 55, "Up")',
      ...verdictFrom("fail", "tossgib"), "Up:", ...verdictFrom("pass", "tossgib")]),
    states: ['TNT1 A 0 A_TossGib("ZxGib", 40)', "TNT1 A -1", "Stop"] },
  // [Doruk-Aksoy] UZDoom reads A_CustomRailgun's limit and leaves it unused, so a limit of 1 still hurts both.
  { id: "railcustomargs", what: "A_CustomRailgun takes spiraloffset, limit and veleffect, and pierces past its limit as UZDoom's does",
    defs: tallTarget("ZxRailFirst") + tallTarget("ZxRailSecond"),
    states: [spawn("ZxRailFirst", 48, 0, 0, asMaster), spawn("ZxRailSecond", 96, 0, 0, asTarget), "TNT1 A 1",
      'TNT1 A 0 A_CustomRailgun(10, 0, "ff 00 00", "ff 00 00", RGF_SILENT, 0, 0, "BulletPuff", 0, 0, 128, 0, 1.0, 1.0, "None", 0, 90, 1, 0)',
      ...hurt("AAPTR_MASTER", "First"), "Goto Failed", "First:", ...hurt("AAPTR_TARGET", "Passed")] },
  // [Doruk-Aksoy] The rail starts and aims from 16 in both engines (UZDoom takes FloatSpeed off the start), the target's middle, so it flies level and its puff lands at 16, where a random one is at least 1/64 off.
  { id: "railpuffz", what: "RGF_NORANDOMPUFFZ spawns a rail's puff at the hit's own height", verdictBy: "ZxFlatPuff", props: ["FloatSpeed 0"],
    defs: actorDef("ZxFlatTarget", [...TARGET_PROPS.filter((p) => !p.startsWith("Height")), "Height 32", "+NOBLOOD"])
      + actorDef("ZxFlatPuff", ["+NOGRAVITY", "+NOBLOCKMAP"], ["TNT1 A 1", 'TNT1 A 0 A_JumpIf(abs(z - 16) < 0.01, "Level")', ...verdictFrom("fail", "railpuffz"),
        "Level:", ...verdictFrom("pass", "railpuffz")]),
    states: [spawn("ZxFlatTarget", 48, 0, 0), "TNT1 A 1",
      'TNT1 A 0 A_CustomRailgun(0, 0, "ff 00 00", "ff 00 00", RGF_SILENT|RGF_NORANDOMPUFFZ, 0, 0, "ZxFlatPuff", 0, 0, 128)', "TNT1 A -1", "Stop"] },
  // [Doruk-Aksoy] A target moving north at 8 a tic: the default aim, 3 tics of it behind, misses, and veleffect 0 aims where it is.
  { id: "railveleffect", what: "A_CustomRailgun's veleffect sets how far behind a moving target it aims",
    defs: actorDef("ZxRailRunner", [...TARGET_PROPS, "+NOBLOOD"], ["TNT1 A 3", "TNT1 A 0 A_Stop", "TNT1 A -1", "Stop"]),
    states: ['TNT1 A 0 A_SpawnItemEx("ZxRailRunner", 64, 0, 24, 0, 8, 0, 0, SXF_NOCHECKPOSITION|SXF_ISTARGET)', "TNT1 A 1",
      'TNT1 A 0 A_CustomRailgun(10, 0, "ff 00 00", "ff 00 00", RGF_SILENT, 1, 0, "BulletPuff", 0, 0, 128)', ...hurt("AAPTR_TARGET", "Failed"),
      'TNT1 A 0 A_CustomRailgun(10, 0, "ff 00 00", "ff 00 00", RGF_SILENT, 1, 0, "BulletPuff", 0, 0, 128, 0, 1.0, 1.0, "None", 0, 270, 0, 0)',
      ...hurt("AAPTR_TARGET", "Passed")] },
  // [Doruk-Aksoy] Ours reads pitch as an angle from 0 to 360 and UZDoom from -90 to 90, so up is past 180 here and below 0 there.
  { id: "facepitch", what: "A_FaceTarget pitches a looker up, a negative pitch, at a target above it", defs: dummy("ZxHighFace", ["Height 16"]),
    states: [pointAt("ZxHighFace", 64, 0, 128), "TNT1 A 0 A_FaceTarget(0, 180)", jumpIf("pitch < -10 || (pitch > 180 && pitch < 350)")] },
  // [Doruk-Aksoy] Both 16 high, so the looker's middle and the target's middle are level, where the old height of 32 looked down.
  { id: "faceshort", what: "A_FaceTarget from a looker shorter than 32 looks from its own middle", props: ["Height 16"], defs: dummy("ZxLevelFace", ["Height 16"]),
    states: [pointAt("ZxLevelFace", 64, 0, 0), "TNT1 A 0 A_FaceTarget(0, 180)", jumpIf("abs(pitch) < 0.01")] },
  // [Doruk-Aksoy] Spawned 16 to the shooter's right and 32 up, the missile must turn left and down to the puff a level bullet leaves at 16.
  { id: "bulletmissile", what: "A_CustomBulletAttack fires its missile at the bullet's puff, which CBAF_PUFFTRACER makes its tracer", verdictBy: "ZxBulletMissile",
    props: ["FloatSpeed 0"],
    defs: actorDef("ZxBulletTarget", [...TARGET_PROPS.filter((p) => !p.startsWith("Height")), "Height 32", "+NOBLOOD"])
      + actorDef("ZxBulletPuff", ["+NOGRAVITY", "+NOBLOCKMAP", "+ALWAYSPUFF", "+PUFFONACTORS"])
      + actorDef("ZxBulletMissile", ["Projectile", "Speed 10", "Radius 2", "Height 2", "Damage 0"], ["TNT1 A 1",
        'TNT1 A 0 A_CheckFlag("ALWAYSPUFF", "Traced", AAPTR_TRACER)', ...verdictFrom("fail", "bulletmissile"),
        "Traced:", 'TNT1 A 0 A_JumpIf(velx > 5 && vely > 0.1 && velz < 0, "Aimed")', ...verdictFrom("fail", "bulletmissile"),
        "Aimed:", ...verdictFrom("pass", "bulletmissile")]),
    states: [spawn("ZxBulletTarget", 64, 0, 0, asTarget), "TNT1 A 1",
      'TNT1 A 0 A_CustomBulletAttack(0, 0, 1, 0, "ZxBulletPuff", 0, CBAF_NORANDOM|CBAF_NOPITCH|CBAF_NORANDOMPUFFZ|CBAF_PUFFTRACER, AAPTR_TARGET, "ZxBulletMissile", 32, 16)',
      "TNT1 A -1", "Stop"] },
  // [Doruk-Aksoy] uzdoom@5b98eade's shadow aim: four faces each, as one random step in 256 is zero.
  { id: "shadowaim", what: "+SHADOWAIM spoils a SEEINVISIBLE looker's aim at a shadowed target", props: ["+SHADOWAIM", "+SEEINVISIBLE"], defs: SHADOW_DEFS,
    states: [pointAt("ZxShadowMark", 64, 0, 0), ...shadowFaces("0, 180", () => jumpIf(SHADOW_OFF_ANGLE))] },
  { id: "shadowaimfactor", what: "ShadowAimFactor 0 aims exactly at a shadowed target", props: ["ShadowAimFactor 0"],
    states: [pointAt("ZxShadowMark", 64, 0, 0), ...shadowFaces("0, 180", () => need(`!(${SHADOW_OFF_ANGLE})`)), "Goto Passed"] },
  { id: "shadowblock", what: "+DOSHADOWBLOCK's aim through a +SHADOWBLOCK actor is spoilt", props: ["+DOSHADOWBLOCK"],
    states: [spawn("ZxShadowWall", 32, 0, 0), pointAt("ZxPlainMark", 96, 0, 0), ...shadowFaces("0, 180", () => jumpIf(SHADOW_OFF_ANGLE))] },
  // [Doruk-Aksoy] The blocker's penalty replaces the shadowed target's, so a zero one in front of it makes the aim exact where the target alone spoils it.
  { id: "shadowpenalty", what: "a SHADOWBLOCK actor's ShadowPenaltyFactor 0 in front of a shadowed target leaves the aim exact",
    states: [spawn("ZxShadowWallFree", 32, 0, 0), pointAt("ZxShadowMark", 96, 0, 0), ...shadowFaces("0, 180", () => need(`!(${SHADOW_OFF_ANGLE})`)), "Goto Passed"] },
  { id: "shadowaimvert", what: "+SHADOWAIMVERT spoils A_FaceTarget's pitch at a shadowed target", props: ["+SHADOWAIMVERT"],
    states: [pointAt("ZxShadowMark", 64, 0, 0), ...shadowFaces("0, 0", () => jumpIf(SHADOW_OFF_PITCH))] },
  // [Doruk-Aksoy] Aimed, the missile climbs at 8.3 to a mark 96 above it; a shadowed pitch of at most 22.4 degrees climbs at 3.8.
  { id: "shadowmissilevert", what: "+SHADOWAIMVERT gives a missile at a shadowed target a random pitch", props: ["+SHADOWAIMVERT"], verdictBy: "ZxShadowShot",
    defs: actorDef("ZxShadowShot", ["Projectile", "Speed 10", "Radius 2", "Height 2", "Damage 0"],
      ["TNT1 A 1", 'TNT1 A 0 A_JumpIf(abs(velz) < 5, "Low")', ...verdictFrom("fail", "shadowmissilevert"), "Low:", ...verdictFrom("pass", "shadowmissilevert")]),
    states: [pointAt("ZxShadowMark", 64, 0, 128), 'TNT1 A 0 A_CustomMissile("ZxShadowShot", 32)', "TNT1 A -1", "Stop"] },
  // [Doruk-Aksoy] The mark is 30 degrees up, which the aim reaches and a quarter of a shadowed pitch (at most 7 degrees) never does.
  { id: "shadowbulletvert", what: "+SHADOWAIMVERT spoils a monster's hitscan pitch, and clearing it hits", props: ["+SHADOWAIMVERT", "ShadowAimFactor 0.25"],
    states: [spawn("ZxShadowTarget", 128, 0, 82, asTarget), "TNT1 A 1", SHADOW_BULLET, ...hurt("AAPTR_TARGET", "Failed"),
      'TNT1 A 0 A_ChangeFlag("SHADOWAIMVERT", false)', SHADOW_BULLET, ...hurt("AAPTR_TARGET", "Passed")] },
  // [Doruk-Aksoy] uzdoom@671291227e: aim 2 (CRF_AIMDIRECT, which DECORATE has no name for) read the cosine table at the whole angle for its offset, past its end for a target to the north.
  { id: "railaimdirect", what: "A_CustomRailgun's CRF_AIMDIRECT with an offset at a target north of it", defs: tallTarget("ZxRailNorth"),
    states: [spawn("ZxRailNorth", 0, -64, 0, asTarget), "TNT1 A 1",
      'TNT1 A 0 A_CustomRailgun(10, 8, "ff 00 00", "ff 00 00", RGF_SILENT, 2, 0, "BulletPuff", 0, 0, 128)', ...hurt("AAPTR_TARGET", "Passed")] },
  { id: "setfriendly", what: "A_SetFriendly sets and clears FRIENDLY",
    states: ["TNT1 A 0 A_SetFriendly(true)", 'TNT1 A 0 A_CheckFlag("FRIENDLY", "Friend")', "Goto Failed", "Friend:", "TNT1 A 0 A_SetFriendly(false)",
      'TNT1 A 0 A_CheckFlag("FRIENDLY", "Failed")', "Goto Passed"] },
  { id: "changecount", what: "A_ChangeCountFlags sets what it is given and leaves FLAG_NO_CHANGE alone", props: ["+COUNTSECRET"],
    states: ["TNT1 A 0 A_ChangeCountFlags(FLAG_NO_CHANGE, 1)", ...flagsState({ COUNTITEM: true, COUNTSECRET: true, COUNTKILL: false }),
      "TNT1 A 0 A_ChangeCountFlags(0, 0, 0)", ...flagsState({ COUNTITEM: false, COUNTSECRET: false, COUNTKILL: false }), "Goto Passed"] },
  { id: "changelink", what: "A_ChangeLinkFlags sets NOBLOCKMAP and NOSECTOR, FLAG_NO_CHANGE leaving one alone",
    states: ["TNT1 A 0 A_ChangeLinkFlags(1)", ...flagsState({ NOBLOCKMAP: true, NOSECTOR: false }), "TNT1 A 0 A_ChangeLinkFlags(0, 1)",
      ...flagsState({ NOBLOCKMAP: false, NOSECTOR: true }), "TNT1 A 0 A_ChangeLinkFlags(FLAG_NO_CHANGE, 0)", ...flagsState({ NOBLOCKMAP: false, NOSECTOR: false }), "Goto Passed"] },
  { id: "setrenderstyle", what: "A_SetRenderStyle sets alpha, clamped to 0..1", states: ["TNT1 A 0 A_SetRenderStyle(0.25, STYLE_Add)", need(near("alpha", 0.25)),
    "TNT1 A 0 A_SetRenderStyle(3, STYLE_Subtract)", jumpIf(near("alpha", 1))] },
  // [Doruk-Aksoy] Moving north and up at 45 degrees; ours reads angles from 0 to 360 and UZDoom pitch from -90 to 90, so 315 is UZDoom's -45.
  { id: "facemovement", what: "A_FaceMovementDirection faces the velocity, its angle turn bounded by anglelimit plus its offset",
    states: ["TNT1 A 0 A_ChangeVelocity(0, 8, 8)", "TNT1 A 0 A_FaceMovementDirection", "TNT1 A 0 A_Stop",
      need(all(near("angle", 90, 0.01), `(${near("pitch", -45, 0.01)} || ${near("pitch", 315, 0.01)})`)),
      "TNT1 A 0 A_SetAngle(0)", "TNT1 A 0 A_ChangeVelocity(0, 8, 0)", "TNT1 A 0 A_FaceMovementDirection(10, 30, 0, FMDF_NOPITCH)", "TNT1 A 0 A_Stop",
      jumpIf(near("angle", 40, 0.01))] },
  // [Doruk-Aksoy] A monster's calls: what they do is judged on a player and a channel (decorateweapons, the sound-channels skill); here both engines take the same arguments.
  { id: "soundsblend", what: "A_StopSounds, A_StopAllSounds, A_SoundVolume, A_StartSoundIfNotSame, A_SetBlend's alpha2, A_SetMugshotState and A_WeaponOffset run on a monster",
    states: ['TNT1 A 0 A_StartSound("misc/i_pkup", CHAN_BODY, CHANF_LOOP)', "TNT1 A 0 A_SoundVolume(CHAN_BODY, 0.5)", "TNT1 A 0 A_StopSounds(2, 1)",
      'TNT1 A 0 A_StartSoundIfNotSame("misc/i_pkup", "misc/i_pkup", CHAN_WEAPON)', "TNT1 A 0 A_StopAllSounds", 'TNT1 A 0 A_SetBlend("Red", 0, 1, "Red", 0.5)',
      'TNT1 A 0 A_SetMugshotState("Grin")', "TNT1 A 0 A_WeaponOffset(3, 2, WOF_ADD)", "Goto Passed"] },
  // [Doruk-Aksoy] Each stock item spawned as the tracer, read and removed again; a clip has none of them.
  { id: "stockitemflags", what: "UZDoom's item flags on the stock items: health, armor, keys, and powerups that never freeze a teleport",
    states: [...STOCK_ITEM_FLAGS.flatMap(([cls, flag], i) => [spawn(cls, 64, 0, 0, asTracer), `TNT1 A 0 A_CheckFlag("${flag}", "Stock${i}", AAPTR_TRACER)`, "Goto Failed",
      `Stock${i}:`, "TNT1 A 0 A_RemoveTracer(RMVF_EVERYTHING)"]),
    spawn("Clip", 64, 0, 0, asTracer), 'TNT1 A 0 A_CheckFlag("ISHEALTH", "Failed", AAPTR_TRACER)', "TNT1 A 0 A_RemoveTracer(RMVF_EVERYTHING)", "Goto Passed"] },
  { id: "itemweaponflags", what: "INVENTORY.NOTELEPORTFREEZE, NOSCREENBLINK, ISARMOR, ISHEALTH and ISKEYITEM, WEAPON.NODEATHDESELECT and NODEATHINPUT, and MASTERNOSEE read as set",
    props: ["+MASTERNOSEE"], defs: actorDef("ZxFlagItem : Inventory", ITEM_FLAGS.map((f) => `+INVENTORY.${f}`))
      + actorDef("ZxFlagGun : Weapon", WEAPON_FLAGS.map((f) => `+WEAPON.${f}`), ["PISG A -1", "Stop", "Ready:", "PISG A 1 A_WeaponReady", "Loop", "Select:",
        "PISG A 1 A_Raise", "Loop", "Deselect:", "PISG A 1 A_Lower", "Loop", "Fire:", "PISG A 1", "Goto Ready"]),
    states: [...[["ZxFlagItem", ITEM_FLAGS], ["ZxFlagGun", WEAPON_FLAGS]].flatMap(([cls, flags]) => [spawn(cls, 64, 0, 0, asTracer),
      ...flags.flatMap((f) => [`TNT1 A 0 A_CheckFlag("${f}", "Has${f}", AAPTR_TRACER)`, "Goto Failed", `Has${f}:`]), "TNT1 A 0 A_RemoveTracer(RMVF_EVERYTHING)"]),
    'TNT1 A 0 A_CheckFlag("MASTERNOSEE", "Passed")'] },
  // [Doruk-Aksoy] Shot straight ahead from 40 up, a missile starts at 40 plus its shooter's bob: none at strength 0, and 16 at strength 2 from phase 16, which a factor near 0 holds there.
  { id: "floatbobstrength", what: "FloatBobStrength 0 leaves a FLOATBOB actor's missiles at their height", verdictBy: "ZxBobShotFlat",
    props: ["+FLOATBOB", "FloatBobStrength 0"], defs: bobShot("ZxBobShotFlat", "floatbobstrength", 40), states: [fireBobShot("ZxBobShotFlat"), "TNT1 A -1", "Stop"] },
  { id: "floatbobfactor", what: "FloatBobFactor scales how fast the bob runs from its FloatBobPhase, and FloatBobStrength how far it reaches", verdictBy: "ZxBobShotHigh",
    props: ["+FLOATBOB", "FloatBobPhase 16", "FloatBobFactor 0.0001", "FloatBobStrength 2"], defs: bobShot("ZxBobShotHigh", "floatbobfactor", 56),
    states: [fireBobShot("ZxBobShotHigh"), "TNT1 A -1", "Stop"] },
  // [Doruk-Aksoy] An Ice actor landing faster than its LandingSpeed stops dead, so one that lands at about -16 against -100 keeps its slide.
  { id: "landingspeed", what: "LandingSpeed sets how fast an Ice actor must land to stop dead", verdictBy: "ZxIceDrop",
    defs: actorDef("ZxIceDrop", ["DamageType Ice", "LandingSpeed -100", "Radius 4", "Height 8", "+NOBLOCKMAP"], ["TNT1 A 1", "Falling:",
      'TNT1 A 1 A_JumpIf(velz == 0, "Landed")', "Loop", "Landed:", 'TNT1 A 0 A_JumpIf(velx > 1, "Slid")', ...verdictFrom("fail", "landingspeed"),
      "Slid:", ...verdictFrom("pass", "landingspeed")]),
    states: ['TNT1 A 0 A_SpawnItemEx("ZxIceDrop", 0, 0, 64, 4, 0, -12, 0, SXF_NOCHECKPOSITION)', "TNT1 A -1", "Stop"] },
  // [Doruk-Aksoy] Ours only: UZDoom adds a random to the powerup's int.max morph time, which overflows and unmorphs the beast the next tic.
  { id: "morphpower", what: "PowerMorph.MonsterClass turns a monster holding the powerup into that class, and back when it runs out", props: ["+ISMONSTER"], fua: true,
    defs: actorDef("ZxPowerBeastMark", ["+NOGRAVITY", "+NOINTERACTION"]) + actorDef("ZxPowerBeast : MorphedMonster", ["Radius 8", "Height 16", "-SOLID"],
      ["TNT1 A 1", 'TNT1 A 0 A_SpawnItemEx("ZxPowerBeastMark", 0, 0, 0, 0, 0, 0, 0, SXF_NOCHECKPOSITION)', "TNT1 A -1", "Stop"])
      + actorDef("ZxMorphPower : PowerMorph", ['PowerMorph.MonsterClass "ZxPowerBeast"']) + actorDef("ZxMorphGiver : PowerupGiver", ["+INVENTORY.AUTOACTIVATE",
        'Powerup.Type "ZxMorphPower"', "Powerup.Duration 10"]),
    states: ['TNT1 A 0 A_GiveInventory("ZxMorphGiver")', "TNT1 A 1", 'TNT1 A 0 A_CheckProximity("Passed", "ZxPowerBeastMark", 64)'] },
  // [Doruk-Aksoy] A MorphedMonster spawned as itself has no unmorphed actor behind it, and killing one crashed P_MorphedDeath.
  { id: "lonebeastdies", what: "a MorphedMonster spawned as itself, with nothing morphed behind it, dies", props: ["+ISMONSTER"],
    defs: actorDef("ZxLoneBeastMark", ["+NOGRAVITY", "+NOINTERACTION"]) + actorDef("ZxLoneBeast : MorphedMonster", ["Health 10", "Radius 8", "Height 16", "-SOLID", "+SHOOTABLE"],
      ["TNT1 A -1", "Stop", "Death:", 'TNT1 A 0 A_SpawnItemEx("ZxLoneBeastMark", 0, 0, 0, 0, 0, 0, 0, SXF_NOCHECKPOSITION)', "TNT1 A -1", "Stop"]),
    states: ['TNT1 A 0 A_SpawnItemEx("ZxLoneBeast", 0, 0, 0, 0, 0, 0, 0, SXF_NOCHECKPOSITION | SXF_SETMASTER)', "TNT1 A 1", "TNT1 A 0 A_KillChildren",
      "TNT1 A 1", 'TNT1 A 0 A_CheckProximity("Passed", "ZxLoneBeastMark", 64)'] },
  // [Doruk-Aksoy] Dropped onto a floor sloping up 128 over 64, steeper than the 0.7071 normal that slides: MaxSlopeSteepness 0 holds one still, and one without slides off.
  { id: "slopesteep", what: "MaxSlopeSteepness 0 keeps an actor from sliding down a steep slope", verdictBy: "ZxSlideStill", slope: true,
    defs: slider("ZxSlideStill", "slopesteep", ["MaxSlopeSteepness 0"], "abs(velx) < 0.01 && abs(vely) < 0.01 && z > 63"),
    states: [spawn("ZxSlideStill", SLOPE_MID, 0, 90), "TNT1 A -1", "Stop"] },
  { id: "slopeslides", what: "an actor without MaxSlopeSteepness slides down the same slope", verdictBy: "ZxSlideGoes", slope: true,
    defs: slider("ZxSlideGoes", "slopeslides", [], "z < 48"), states: [spawn("ZxSlideGoes", SLOPE_MID, 0, 90), "TNT1 A -1", "Stop"] },
  // [Doruk-Aksoy] uzdoom@e61ab4cbe2: a holder points at a NOSAVEGAME actor and watches it, so after a load (judgeSave, ours) the actor is gone and the holder, its pointer nulled, leaves ZxNoSaveFreed.
  { id: "nosavegame", what: "+NOSAVEGAME reads as set on the actor a holder points at", verdictBy: "ZxNoSaveHolder",
    defs: actorDef("ZxNoSaveKid", ["+NOGRAVITY", "+NOINTERACTION", "+NOSAVEGAME"]) + dummy("ZxNoSaveFreed")
      + actorDef("ZxNoSaveHolder", ["+NOGRAVITY", "+NOINTERACTION"], ["TNT1 A 1", spawn("ZxNoSaveKid", 0, 0, 0, "SXF_NOCHECKPOSITION|SXF_ISTRACER"), "TNT1 A 2",
        'TNT1 A 0 A_CheckFlag("NOSAVEGAME", "Held", AAPTR_TRACER)', ...verdictFrom("fail", "nosavegame"),
        "Held:", 'TNT1 A 0 A_Log("zxcheck nosavegame pass")', spawn("ZxPass_nosavegame", 0, 0, 0),
        "Watch:", "TNT1 A 1", 'TNT1 A 0 A_CheckFlag("NOSAVEGAME", "Watch", AAPTR_TRACER)', spawn("ZxNoSaveFreed", 0, 0, 0), "TNT1 A -1", "Stop"]),
    states: [spawn("ZxNoSaveHolder", 0, 0, 0), "TNT1 A -1", "Stop"] },
  // [Doruk-Aksoy] uzdoom@62afe5f0a9: a quoted string is a name, so a CVar's text compares with one regardless of case, as two names do.
  { id: "cvarstring", what: "GetCVarString compared with quoted strings, and two quoted strings, regardless of case",
    vars: ["var int user_n;"], states: [jumpIf(all(`GetCVarString("${CVARINFO_NAME}") == "user_n"`, `GetCVarString("${CVARINFO_NAME}") == "USER_N"`, '"Abc" == "aBC"',
      `GetCVarString("${CVARINFO_MIXED}") == "mixedval"`, `GetCVarString("${CVARINFO_MIXED}") != "mixedvar"`))] },
  // [Doruk-Aksoy] uzdoom@db9f4c1385: a jump's target as an expression counts frames on from its own, by a user variable when it runs and a constant one now.
  { id: "jumpoffset", what: "a jump target given as a user variable and as a constant expression in parentheses", vars: ["var int user_n;"],
    states: ['TNT1 A 0 A_SetUserVar("user_n", 2)', "TNT1 A 0 A_Jump(256, user_n)", "TNT1 A 0", "Goto Failed",
      "TNT1 A 0 A_JumpIf(user_n == 2, (1 + 1))", "TNT1 A 0", "Goto Failed", "TNT1 A 0", "Goto Passed"] },
  // [Doruk-Aksoy] uzdoom@dfa4f38c8f: A_SetVisibleRotation over the class's range, VRF_NOPITCHEND keeping one bound, then VRF_NOANGLE keeping both angles.
  { id: "visiblerotation", what: "A_SetVisibleRotation sets VisibleAngles and VisiblePitch, each VRF_ flag keeping its bound",
    props: ["+MASKROTATION", "VisibleAngles -45, 45", "VisiblePitch -90, 90"],
    states: [need(all(near("VisibleStartAngle", -45), near("VisibleEndPitch", 90))),
      "TNT1 A 0 A_SetVisibleRotation(-10, 20, -30, 40, VRF_NOPITCHEND)",
      need(all(near("VisibleStartAngle", -10), near("VisibleEndAngle", 20), near("VisibleStartPitch", -30), near("VisibleEndPitch", 90))),
      "TNT1 A 0 A_SetVisibleRotation(70, 80, 5, 6, VRF_NOANGLE)",
      jumpIf(all(near("VisibleStartAngle", -10), near("VisibleEndAngle", 20), near("VisibleStartPitch", 5), near("VisibleEndPitch", 6)))] },
  // [Doruk-Aksoy] uzdoom@dfed6ac1fb: the class's sprite angles, then the setters', each read back by its query; ours only, as UZDoom reads them only from ZScript.
  { id: "spriteangle", fua: true, what: "SpriteAngle, SpriteRotation and +SPRITEANGLE, A_SetSpriteAngle and A_SetSpriteRotation, read by GetSpriteAngle and GetSpriteRotation",
    props: ["+SPRITEANGLE", "SpriteAngle 90", "SpriteRotation 45"], states: [need(all(near("GetSpriteAngle()", 90), near("GetSpriteRotation()", 45))),
      "TNT1 A 0 A_SetSpriteAngle(200)", "TNT1 A 0 A_SetSpriteRotation(-30)", 'TNT1 A 0 A_CheckFlag("SPRITEANGLE", "Locked")', "Goto Failed",
      "Locked:", jumpIf(all(near("GetSpriteAngle()", 200), near("GetSpriteRotation()", -30)))] },
  // [Doruk-Aksoy] uzdoom@b6a4511dd1: a SpawnID past 255, spawned by Thing_SpawnNoFog at the TID the check gives itself.
  { id: "spawnid", what: "a SpawnID past 255 spawned by Thing_SpawnNoFog", defs: dummy("ZxSpawnId300", ["SpawnID 300"]),
    states: ["TNT1 A 0 Thing_ChangeTID(0, 9301)", "TNT1 A 0 Thing_SpawnNoFog(9301, 300, 0, 0)", 'TNT1 A 0 A_CheckProximity("Passed", "ZxSpawnId300", 16)'] },
  // [Doruk-Aksoy] uzdoom@c4f0f95ec8: what a monster-less check aims at, the only actor near it with NOBLOOD.
  { id: "linetarget", what: "AAPTR_LINETARGET names the actor a non-player aims at", defs: actorDef("ZxAimTarget", [...TARGET_PROPS, "+NOBLOOD"]),
    states: [spawn("ZxAimTarget", 64, 0, 0), 'TNT1 A 0 A_CheckFlag("NOBLOOD", "Passed", AAPTR_LINETARGET)'] },
  // [Doruk-Aksoy] uzdoom@ad14caa800, uzdoom@af9478f818: half the reference's 40 height up, its 10 radius ahead, its velocity, and its 20 pitch plus 10.
  { id: "warpoffsets", what: "A_Warp's height, radius and pitch offsets with WARPF_COPYVELOCITY and WARPF_COPYPITCH", vars: ["var float user_x;"],
    defs: actorDef("ZxWarpRef", ["+NOGRAVITY", "+NOINTERACTION", "Radius 10", "Height 40"], ["TNT1 A 1", "Stop"]),
    states: ['TNT1 A 0 A_SetUserVarFloat("user_x", x)', "TNT1 A 0 A_SetPitch(20)",
      'TNT1 A 0 A_SpawnItemEx("ZxWarpRef", 64, 0, 0, 2, 0, 1, 0, SXF_NOCHECKPOSITION|SXF_ISTARGET|SXF_TRANSFERPITCH)', "TNT1 A 0 A_SetPitch(0)",
      'TNT1 A 0 A_Warp(AAPTR_TARGET, 0, 0, 0, 0, WARPF_NOCHECKPOSITION|WARPF_COPYVELOCITY|WARPF_COPYPITCH, "", 0.5, 1, 10)',
      need(all(near("velx", 2), near("velz", 1))), "TNT1 A 0 A_Stop", jumpIf(all(near("x - user_x", 74), near("z", 20), near("pitch", 30)))] },
  // [Doruk-Aksoy] uzdoom@efce2a200c: WARPF_USETID takes the reference by its TID, 96 to the check's right.
  { id: "warptid", what: "A_Warp's WARPF_USETID", defs: dummy("ZxWarpTidRef"),
    states: ['TNT1 A 0 A_SpawnItemEx("ZxWarpTidRef", 0, 96, 0, 0, 0, 0, 0, SXF_NOCHECKPOSITION|SXF_ISTARGET, 0, 9302)', need(near("GetDistance(true)", 96)),
      "TNT1 A 0 A_Warp(9302, 0, 0, 0, 0, WARPF_USETID|WARPF_NOCHECKPOSITION)", jumpIf(near("GetDistance(true)", 0))] },
  // [Doruk-Aksoy] uzdoom@c099cd4581, uzdoom@f787056198: A_SpawnParticle with every argument and flag runs, its particles each machine's own and read by no rpc.
  { id: "spawnparticle", what: "A_SpawnParticle with every argument and SPF_ flag",
    states: ['TNT1 A 0 A_SpawnParticle("Red", SPF_FULLBRIGHT|SPF_RELATIVE|SPF_NOTIMEFREEZE, 20, 4, 90, 8, 0, 16, 1, 0, 0.5, 0, 0, -0.05, 0.75, 0.05, 0.1)',
      "Goto Passed"] },
  // [Doruk-Aksoy] uzdoom@7973ab9c6b and CVARINFO's cheat: this pk3's CVars of both read their defaults.
  { id: "cvarkinds", what: "CVARINFO's nosave and cheat CVars", states: [jumpIf(all(`GetCVar("${CVARINFO_NOSAVE}") == 4`, `GetCVar("${CVARINFO_CHEAT}") == 3`))] },
  // [Doruk-Aksoy] Ours only: UZDoom's DECORATE takes no call where a string or name parameter is wanted, and stops loading.
  { id: "cvarstringname", what: "a name and a string parameter given by GetCVarString", vars: ["var int user_n;"], fua: true,
    states: [`TNT1 A 0 A_SetUserVar(GetCVarString("${CVARINFO_NAME}"), 7)`, need("user_n == 7"), `TNT1 A 0 A_CheckFlag(GetCVarString("${CVARINFO_FLAG}"), "Passed")`] },
  // [Doruk-Aksoy] uzdoom@62afe5f0a9: an actor method named without parentheses is a call, as ICantBelieveItsNotVanilla's GetSpawnHealth/2.
  { id: "baremethod", what: "an actor method named without parentheses", props: ["Health 77"],
    states: [jumpIf(all("GetSpawnHealth == 77", "GetSpawnHealth/7 == 11"))] },
  // [Doruk-Aksoy] uzdoom@62afe5f0a9: States(Actor) on an item, whose spawn states read its own variable with no warning, and an item without it, which warns as UZDoom does.
  { id: "statequalifier", what: "States(Actor), and an item's own variable read in its own spawn states", defs: ownVarItem("ZxQualItem", "statequalifier", true),
    states: [spawn("ZxQualItem", 0, 0, 0), "TNT1 A -1", "Stop"], verdictBy: "ZxQualItem" },
  { id: "ambiguousread", what: "an item's own variable read in its spawn states without States(Actor)", defs: ownVarItem("ZxAmbigItem", "ambiguousread", false),
    states: [spawn("ZxAmbigItem", 0, 0, 0), "TNT1 A -1", "Stop"], verdictBy: "ZxAmbigItem" },
  // [Doruk-Aksoy] Ours only: an item's own variable read in its Pickup state, where self is the check that took it, reads the check's variable of that name, not
  // [Doruk-Aksoy] the check's memory at the item's offset; UZDoom refuses the load ("Unsafe state call").
  { id: "ambiguouspickup", what: "an item's own variable read where self is its taker reads the taker's", fua: true, vars: ["var int user_c;"],
    defs: ambiguousPickup("ZxAmbigPickup", "ambiguouspickup", 3),
    states: ['TNT1 A 0 A_SetUserVar("user_c", 3)', 'TNT1 A 0 A_GiveInventory("ZxAmbigPickup")', "TNT1 A -1", "Stop"], verdictBy: "ZxAmbigPickup" },
  // [Doruk-Aksoy] uzdoom@d819aafcf3: a second class of a name is renamed, so the name spawns the first one (health 11, not 22).
  { id: "dupclass", what: "the first of two classes of one name keeps it", defs: actorDef("ZxDupTwin", ["Health 11", "+NOGRAVITY"]) + actorDef("ZxDupTwin", ["Health 22", "+NOGRAVITY"]),
    states: [spawn("ZxDupTwin", 64, 0, 0, asTracer), 'TNT1 A 0 A_JumpIfHealthLower(20, "Passed", AAPTR_TRACER)'] },
  // [Doruk-Aksoy] uzdoom@62afe5f0a9: UZDoom keeps angles as the doubles written, so each reads back as written, a negative one and one past a turn included.
  { id: "exactangles", what: "angle 10, -10, 370, A_SetAngle(-45), pitch -10, A_SetPitch(-20) and roll -5 read back as written, and SPF_FORCECLAMP stops at -89",
    states: ["TNT1 A 0 { angle = 10; }", need("angle == 10"), "TNT1 A 0 { angle = -10; }", need("angle == -10"), "TNT1 A 0 { angle = 370; }", need("angle == 370"),
      "TNT1 A 0 A_SetAngle(-45)", need("angle == -45"), "TNT1 A 0 { pitch = -10; }", need("pitch == -10"), "TNT1 A 0 A_SetPitch(-20)", need("pitch == -20"), "TNT1 A 0 A_SetPitch(-120, SPF_FORCECLAMP)", need("pitch == -89"),
      "TNT1 A 0 { roll = -5; }", jumpIf("roll == -5")] },
  // [Doruk-Aksoy] uzdoom@62afe5f0a9: and alpha, scale and every other fraction as the doubles written, so 0.3 is 0.3, not 0.300003.
  { id: "exactfractions", what: "alpha 0.3, scale 1.1, A_SetScale(1.3, 0.7) and Speed 0.3 read back as written", props: ["Speed 0.3"],
    states: ["TNT1 A 0 { scalex = 1.1; }", need("scalex == 1.1"), "TNT1 A 0 A_SetRenderStyle(0.3, STYLE_Translucent)", need("alpha == 0.3"),
      "TNT1 A 0 A_SetScale(1.3, 0.7)", need("scalex == 1.3 && scaley == 0.7"), jumpIf("speed == 0.3")] },
  // [Doruk-Aksoy] uzdoom@62afe5f0a9: an actor's own state is its own invoker, and self, invoker and stateinfo are set, in a { } block.
  { id: "invokerself", what: "invoker == self, and self, invoker and stateinfo true, in an actor's block", vars: ["var int user_n;"],
    states: ["TNT1 A 0 { if (invoker == self) { user_n = 1; } if (!(invoker != self)) { user_n += 2; } if (self && invoker && stateinfo) { user_n += 4; } }", jumpIf("user_n == 7")] },
  // [Doruk-Aksoy] uzdoom@62afe5f0a9: an item's Pickup chain runs with its taker as self and the item as invoker.
  { id: "invokeritem", what: "invoker != self in an item's Pickup chain",
    defs: invokerPickup("ZxInvItem", "invokeritem", ['TNT1 A 0 { return A_JumpIf(invoker != self && stateinfo, "Right"); }']),
    states: ['TNT1 A 0 A_GiveInventory("ZxInvItem")', "TNT1 A -1", "Stop"], verdictBy: "ZxInvItem" },
  // [Doruk-Aksoy] Ours only: invoker and stateinfo in any expression, and invoker.x, self.x and stateinfo.x, which UZDoom's DECORATE has no '.' for.
  { id: "invokerdot", what: "invoker.x and self.x read and written, stateinfo's fields in an actor's state, invoker in A_JumpIf", fua: true, vars: ["var int user_n;", "var int user_a[3];"],
    states: ["TNT1 A 0 { user_n = 3; invoker.user_n += 2; self.user_n++; invoker.user_a[1] = 9; angle = 30; }", need("user_n == 6 && invoker.user_n == 6 && self.user_n == 6"),
      need("invoker.user_a[1] == 9 && user_a[1] == 9 && invoker.angle == 30 && self.angle == 30"), need("stateinfo.mStateType == 0 && stateinfo.mPSPIndex == 0"),
      "TNT1 A 0 A_JumpIf(stateinfo, 2)", 'TNT1 A 0 A_Jump(256, "Failed")', 'TNT1 A 0 A_JumpIf(invoker == self && stateinfo, "Passed")'] },
  // [Doruk-Aksoy] Ours only: an item's chain writes and reads its own variable through invoker, leaving its taker's of that name alone, and reads as a chain.
  { id: "invokeritemdot", what: "invoker.user_c written and read in an item's Pickup chain, the taker's own untouched", fua: true, vars: ["var int user_c;"],
    defs: invokerPickup("ZxInvDotItem", "invokeritemdot", ["TNT1 A 0 { invoker.user_c = 4; invoker.user_c *= 2; }",
      'TNT1 A 0 A_JumpIf(invoker.user_c == 8 && stateinfo.mStateType == 2 && stateinfo.mPSPIndex == 0 && invoker != self, "Right")']),
    states: ['TNT1 A 0 A_GiveInventory("ZxInvDotItem")', need("user_c == 0"), "TNT1 A -1", "Stop"], verdictBy: "ZxInvDotItem" },
  { id: "constnumbers", what: "UZDoom's plain numbers, layer ids and the newer flag constants",
    states: [need(all("MAXPLAYERS == 64", "DEFMELEERANGE == 64", near("SAWRANGE", 64), "WEAPONBOTTOM == 128", "WEAPONTOP == 32")),
      need(all(near("M_PI", 3.14159), near("M_E", 2.71828), near("M_SQRT2", 1.41421), near("M_LN2", 0.69315))),
      need(all("PSP_TARGETCENTER == 2147483645", "PSP_TARGETLEFT == 2147483646", "PSP_TARGETRIGHT == 2147483647")),
      need(all("MRF_UNDOBYTIMEOUT == 4096", "MRF_UNDOALWAYS == 8192", "MRF_TRANSFERTRANSLATION == 16384", "MRF_KEEPARMOR == 32768",
        "MRF_IGNOREINVULN == 65536", "MRF_STANDARDUNDOING == 4108", "MRF_OLDEFFECTS == 0")),
      jumpIf(all("SF_STEALARMOR == 128", "SF_NORANDOMPUFFZ == 256", "BF_ONLYVISIBLETHINGS == 16", "TF_OVERRIDE == 1024", "TF_SENSITIVEZ == 2048",
        "TF_KEEPORIENTATION == 24", "TF_NOFOG == 192"))] },
  // [Doruk-Aksoy] A morph style property names MRF_TRANSFERTRANSLATION, which a build without it refuses to load.
  { id: "morphstylename", what: "PowerMorph.MorphStyle takes MRF_TRANSFERTRANSLATION",
    defs: actorDef("ZxStylePower : PowerMorph", ['PowerMorph.PlayerClass "DoomPlayer"', "PowerMorph.MorphStyle MRF_FULLHEALTH|MRF_TRANSFERTRANSLATION"]),
    states: [jumpIf("MRF_TRANSFERTRANSLATION == 16384")] },
  // [Doruk-Aksoy] A +NOTELEPORT target stays put without TF_OVERRIDE and goes to the spot with it, each refusal or move read by its distance.
  { id: "teleportoverride", what: "A_Teleport's TF_OVERRIDE moves a NOTELEPORT actor",
    defs: actorDef("ZxTeleSpotO : BossSpot", ["+NOGRAVITY"]) + actorDef("ZxNoTelee", ["+NOTELEPORT", "+NOGRAVITY", "Radius 8", "Height 16"]),
    states: [spawn("ZxNoTelee", 0, 64, 0, "SXF_NOCHECKPOSITION|SXF_ISTARGET"), spawn("ZxTeleSpotO", 96, 0, 0), "TNT1 A 1",
      'TNT1 A 0 A_Teleport("Failed", "ZxTeleSpotO", "", TF_NOFOG, 0, 0, AAPTR_TARGET)', need(near("GetDistance(false)", 64)),
      'TNT1 A 0 A_Teleport("Moved", "ZxTeleSpotO", "", TF_OVERRIDE|TF_NOFOG, 0, 0, AAPTR_TARGET)', "Goto Failed", "Moved:", jumpIf(near("GetDistance(false)", 96))] },
  // [Doruk-Aksoy] A spot 248 up leaves a 16-tall actor through the 256 ceiling, which TF_SENSITIVEZ refuses and a plain TF_USESPOTZ fits under.
  { id: "teleportsensitivez", what: "A_Teleport's TF_SENSITIVEZ fails where the actor would not fit",
    defs: actorDef("ZxTeleSpotZ : BossSpot", ["+NOGRAVITY", "Height 1"]) + actorDef("ZxTallTelee", ["+NOGRAVITY", "Radius 8", "Height 16"]),
    states: [spawn("ZxTallTelee", 0, 64, 0, "SXF_NOCHECKPOSITION|SXF_ISTARGET"), spawn("ZxTeleSpotZ", 96, 0, 248), "TNT1 A 1",
      'TNT1 A 0 A_Teleport("Failed", "ZxTeleSpotZ", "", TF_SENSITIVEZ|TF_USESPOTZ|TF_NOFOG, 0, 0, AAPTR_TARGET)', need(near("GetDistance(false)", 64)),
      'TNT1 A 0 A_Teleport("Moved", "ZxTeleSpotZ", "", TF_USESPOTZ|TF_NOFOG, 0, 0, AAPTR_TARGET)', "Goto Failed", "Moved:", jumpIf(near("GetDistance(false)", 96))] },
  // [Doruk-Aksoy] Of two monsters beside the blaster, the +MVISBLOCKED one it cannot see stays and the other is pushed away.
  { id: "blastvisible", what: "A_Blast's BF_ONLYVISIBLETHINGS leaves what the blaster cannot see",
    defs: actorDef("ZxBlastHidden", ["+ISMONSTER", "+MVISBLOCKED", "+NOGRAVITY", "Health 100", "Radius 8", "Height 16"])
      + actorDef("ZxBlastSeen", ["+ISMONSTER", "+NOGRAVITY", "Health 100", "Radius 8", "Height 16"]),
    states: [spawn("ZxBlastHidden", 32, 0, 0, "SXF_NOCHECKPOSITION|SXF_ISTARGET"), spawn("ZxBlastSeen", -32, 0, 0, "SXF_NOCHECKPOSITION|SXF_ISMASTER"), "TNT1 A 1",
      'TNT1 A 0 A_Blast(BF_ONLYVISIBLETHINGS|BF_DONTWARN, 255, 48, 20)', "TNT1 A 4",
      jumpIf(all(near("GetDistance(false, AAPTR_TARGET)", 32, 0.5), "GetDistance(false, AAPTR_MASTER) > 48"))] },
  // [Doruk-Aksoy] Actor's static angle helpers, through binary angles as UZDoom's, so a half turn reads -180.
  { id: "anglehelpers", what: "deltaangle, absangle, Normalize180, BobSin",
    states: [jumpIf(all(near("deltaangle(350, 10)", 20), near("deltaangle(10, 350)", -20), near("absangle(10, 350)", 20), near("deltaangle(0, 180)", -180),
      near("Normalize180(570)", -150), near("BobSin(16)", 8), near("BobSin(48)", -8)))] },
  { id: "checkinventory", what: "CheckInventory and CheckArmorType as true/false functions",
    defs: actorDef("ZxCheckToken : Inventory", ["Inventory.MaxAmount 3"]),
    states: ['TNT1 A 0 A_GiveInventory("ZxCheckToken", 2)', need(all('CheckInventory("ZxCheckToken", 2)', '!CheckInventory("ZxCheckToken", 3)', '!CheckInventory("ZxCheckToken", 0)',
      '!CheckInventory("ZxCheckToken", 1, AAPTR_TARGET)', '!CheckArmorType("GreenArmor")')),
      'TNT1 A 0 A_GiveInventory("ZxCheckToken", 1)', jumpIf('CheckInventory("ZxCheckToken", 0)')] },
  // [Doruk-Aksoy] No player stands within a unit of the check, and every player within a hundred thousand once a server has one.
  { id: "checkrange", what: "CheckRange and CheckSightOrRange as true/false functions",
    states: ["NoPlayer:", "TNT1 A 1", 'TNT1 A 0 A_JumpIf(CheckRange(100000), "NoPlayer")', jumpIf(all("CheckRange(1)", "CheckRange(1, true)", "!CheckRange(100000)", "!CheckSightOrRange(100000)"))] },
  { id: "checklos", what: "CheckLOF, CheckIfTargetInLOS and CheckIfInTargetLOS on a target in the open",
    defs: actorDef("ZxLosTarget", [...TARGET_PROPS, "+SOLID"]),
    states: [pointAt("ZxLosTarget", 96, 0, 0), "TNT1 A 1", jumpIf(all("CheckLOF(0)", "CheckIfTargetInLOS(0)", "CheckIfInTargetLOS(0)", "CheckIfTargetInLOS(90)",
      "!CheckIfTargetInLOS(0, 0, 50)", "!CheckLOF(0, 50)"))] },
  { id: "checkproximity", what: "CheckProximity as a true/false function", defs: dummy("ZxProxDummy"),
    states: [spawn("ZxProxDummy", 64, 0, 0), jumpIf(all('CheckProximity("ZxProxDummy", 100)', '!CheckProximity("ZxProxDummy", 32)', '!CheckProximity("ZxProxDummy", 100, 2)'))] },
  { id: "checkblockfn", what: "CheckBlock as a true/false function", props: ["+SOLID", "Radius 16", "Height 56"],
    defs: actorDef("ZxBlockerFn", ["+SOLID", "+NOGRAVITY", "Radius 16", "Height 56"]),
    states: [spawn("ZxBlockerFn", 40, 0, 0), jumpIf(all("CheckBlock(0, AAPTR_DEFAULT, 30, 0)", "!CheckBlock(0, AAPTR_DEFAULT, -80, 0)"))] },
  { id: "checkmonster", what: "CheckMeleeRange and CheckKeys", defs: actorDef("ZxMeleeTarget", [...TARGET_PROPS, "+SOLID"]),
    states: [pointAt("ZxMeleeTarget", 32, 0, 0), "TNT1 A 1", jumpIf(all("CheckMeleeRange(-1)", "!CheckMeleeRange(1)", "CheckKeys(0, false)", "!CheckKeys(1, false, true)"))] },
  { id: "actorqueries", what: "GetAge, GetLevelSpawnTime, GetTag, GetSpecies, PlayerNumber, CountsAsKill, isFrozen, GetGravity, GetDefaultSpeed, AccuracyFactor",
    props: ["-NOGRAVITY", "Gravity 0.5", 'Tag "Zx Tagged"', 'Species "ZxKind"', "Accuracy 40"],
    states: ["TNT1 A 5", jumpIf(all("GetAge() >= 5", "GetAge() < 10", "GetLevelSpawnTime() >= 0", 'GetTag("") == "Zx Tagged"',
      'GetSpecies() == "ZxKind"', "PlayerNumber() == 0", "!CountsAsKill()", "!isFrozen()", near("GetGravity()", 0.5), near('GetDefaultSpeed("DoomImpBall")', 10),
      near("AccuracyFactor()", 0.25)))] },
  // [Doruk-Aksoy] UZDoom's Actor fields ours keeps elsewhere, read bare: each set one, each class value's own default, and a set sound or colour against an unset one.
  { id: "fieldreads", what: "DamageType, PainChance, Species, SeeSound, ExplosionDamage, DeathHeight, WoundHealth, Obituary and their unset defaults",
    props: ['DamageType "ZxFire"', "PainChance 77", 'Species "ZxKind"', 'SeeSound "imp/sight"', "ExplosionDamage 33", "DeathHeight 12", "WoundHealth 9",
      'Obituary "zx ob"', 'BloodColor "ff 00 00"'],
    states: [jumpIf(all('DamageType == "ZxFire"', "PainChance == 77", 'Species == "ZxKind"', "SeeSound != PainSound", "SeeSound == SeeSound",
      "ExplosionDamage == 33", near("DeathHeight", 12), near("BurnHeight", -1), "WoundHealth == 9", 'Obituary == "zx ob"', near("MissileHeight", 32),
      near("FastSpeed", -1), near("ExplosionRadius", -1), "MeleeDamage == 0", near("pushfactor", 0.25), near("CameraFOV", 90), near("RadiusDamageFactor", 1),
      'BloodType == "Blood"', 'PainType == "None"', "BloodColor != fillcolor"))] },
  // [Doruk-Aksoy] Ours only, as UZDoom's DECORATE refuses text there: a colour matches by red, green and blue whatever its alpha byte holds, text a script reads is looked up as it runs, and text naming nothing is warned of at load.
  { id: "textcompare", fua: true, what: "a sound and a colour compared with the text naming them, and load warnings on text naming none",
    props: ['SeeSound "imp/sight"', 'BloodColor "ff 00 00"', 'StencilColor "00 00 ff"'],
    states: [need('SeeSound == "imp/sight"'), need('SeeSound != "imp/pain"'), need('PainSound == ""'), need('BloodColor == "ff 00 00"'), need('BloodColor == "red"'),
      need('BloodColor != "00 00 fe"'), need('fillcolor == "#00f"'), need(`BloodColor == GetCVarString("${CVARINFO_COLOUR}")`),
      `${need('SeeSound != "zx/nosuchsound"')} ${warnMark("sound")}`, `${need('BloodColor != "zxnotacolour" || 1')} ${warnMark("colour")}`, "Goto Passed"] },
  { id: "flagreads", what: "b<FLAG> reads", props: ["+SHOOTABLE", "+DONTTHRUST"],
    states: [jumpIf(all("bSHOOTABLE", "bDONTTHRUST", "!bNOBLOCKMAP", "bNOGRAVITY == 1", "bSolid == 0"))] },
  { id: "globals", what: "gametic, multiplayer, consoleplayer, GameTicRate", states: ["TNT1 A 1", jumpIf(all("gametic > 0", "multiplayer >= 0", "consoleplayer >= 0", "GameTicRate == 35"))] },
  // [Doruk-Aksoy] uzdoom@1dcbe43d95: a GLDEFS light attached is true and an undefined one false, a direct light true, a removal true once and false for an id not attached.
  { id: "attachlight", what: "A_AttachLightDef, A_AttachLight and A_RemoveLight's results", vars: ["var int user_n;"],
    states: [`TNT1 A 0 { if (A_AttachLightDef("a", "${ATTACH_DEF}")) { user_n = 1; } if (!A_AttachLightDef("b", "ZXNOSUCHLIGHT")) { user_n += 2; } `
      + 'if (A_AttachLight("c", 0, "ff 00 00", 32, 32)) { user_n += 4; } if (A_RemoveLight("a")) { user_n += 8; } if (!A_RemoveLight("a")) { user_n += 16; } '
      + 'if (!A_RemoveLight("b")) { user_n += 32; } }', jumpIf("user_n == 63")] },
];

export const checkClass = (c) => `ZxChk_${c.id}`;
export const checksFor = (withFua = true) => CHECKS.filter((c) => withFua || !c.fua);
export const checkDecorate = (c) => checkActor(c, FIRST_NUM + CHECKS.indexOf(c), { className: checkClass(c), verdictBy: c.verdictBy });

// [Doruk-Aksoy] The flags word's bits the live changes read (actor.h).
const MF = { NOSECTOR: 0x8, NOBLOCKMAP: 0x10, COUNTKILL: 0x400000, COUNTITEM: 0x800000, FRIENDLY: 0x8000000 };

// [Doruk-Aksoy] A colour style's DECORATE name and its STYLE_ constant must be one style, and A_SetRenderStyle's must reach every client.
const colourStyleLive = (name) => [
  { cls: `ZxLive${name}Ref`, props: [`RenderStyle ${name}`], states: ["TNT1 A 2"], expect: () => true, what: "the style it starts with", same: ["style"] },
  { cls: `ZxLive${name}`, states: ["TNT1 A 2", `TNT1 A 0 A_SetRenderStyle(1, STYLE_${name})`], what: `drawn as ${name}`, same: ["style"],
    expect: (r, actors) => r.style === actors.find((a) => a.c === `ZxLive${name}Ref`)?.style },
];

// [Doruk-Aksoy] Actors script 1 spawns once the clients are in, so their changes go out live rather than with the join: each one's class, what it does, and what a client must then hold.
// [Doruk-Aksoy] `same` names the row fields a client must share with the server, and `bits` the only bits of one compared, since a snapshot client hides its legacy copy with NOSECTOR.
// [Doruk-Aksoy] ZxLiveModel's overrides as features/change-model writes them.
export const MODEL_TEXT = "ZXMDL1\nD\t\nF\t1\t64\t0\nS\t-1\t-1\t\t\t0\nS\t-2\t0\t\t\t0\nK\t\tBROWN1\n";
export const LIVE = [
  { cls: "ZxLiveNone", props: ['Translation "Ice"'], states: ["TNT1 A 2", 'TNT1 A 0 A_SetTranslation("None")'], expect: (r) => r.tr === 0, what: "translation 0" },
  { cls: "ZxLiveReset", props: ['Translation "Ice"'], fua: true, what: "the class's translation back",
    states: ["TNT1 A 2", 'TNT1 A 0 A_SetTranslation("None")', "TNT1 A 10", "TNT1 A 0 A_fua_ResetTranslation"], expect: (r) => r.tr !== 0 },
  { cls: "ZxLiveScale", states: ["TNT1 A 2", "TNT1 A 0 A_SetScale(2, 0, AAPTR_DEFAULT, true)"], expect: (r) => r.sx === 2 && r.sy === 0, what: "scale 2x0" },
  // [Doruk-Aksoy] A_SetRenderStyle's style must be the one a class of `RenderStyle Add` starts with, and its alpha a quarter.
  { cls: "ZxLiveAddRef", props: ["RenderStyle Add"], states: ["TNT1 A 2"], expect: () => true, what: "the style it starts with", same: ["style"] },
  { cls: "ZxLiveStyle", states: ["TNT1 A 2", "TNT1 A 0 A_SetRenderStyle(0.25, STYLE_Add)"], what: "alpha 0.25 drawn as Add", same: ["alpha", "style"],
    expect: (r, actors) => Math.abs(r.alpha - 0.25) < 1e-6 && r.style === actors.find((a) => a.c === "ZxLiveAddRef")?.style },
  ...["Multiply", "ColorBlend", "ColorAdd"].flatMap(colourStyleLive),
  { cls: "ZxLiveFriend", states: ["TNT1 A 2", "TNT1 A 0 A_SetFriendly(true)"], expect: (r) => (r.fl & MF.FRIENDLY) !== 0, what: "FRIENDLY", same: ["fl"], bits: { fl: MF.FRIENDLY } },
  // [Kaori-Chani] At level 3 a client holds only the mirror, whose NOBLOCKMAP is the snapshot module's own, so there only the NOSECTOR the FLAGS group carries is held.
  { cls: "ZxLiveLink", states: ["TNT1 A 2", "TNT1 A 0 A_ChangeLinkFlags(1, 1)"], expect: (r) => (r.fl & (MF.NOBLOCKMAP | MF.NOSECTOR)) === (MF.NOBLOCKMAP | MF.NOSECTOR),
    what: "NOBLOCKMAP and NOSECTOR", same: ["fl"], bits: { fl: MF.NOBLOCKMAP },
    mirror3: { expect: (r) => (r.fl & MF.NOSECTOR) !== 0, what: "NOSECTOR", bits: { fl: MF.NOSECTOR } } },
  { cls: "ZxLiveCount", states: ["TNT1 A 2", "TNT1 A 0 A_ChangeCountFlags(FLAG_NO_CHANGE, 1)"], expect: (r) => (r.fl & (MF.COUNTITEM | MF.COUNTKILL)) === MF.COUNTITEM,
    what: "COUNTITEM alone", same: ["fl"], bits: { fl: MF.COUNTITEM | MF.COUNTKILL } },
  // [Doruk-Aksoy] A_CopySpriteFrame's look must reach every legacy client.
  // [Kaori-Chani] And a snapshot client's mirror, whose props carry the copied sprite with the state it is drawn in.
  { cls: "ZxLiveCopy", defs: actorDef("ZxLiveCopySrc", ["+NOGRAVITY", "+NOINTERACTION"], ["BON2 C -1", "Stop"]), what: "sprite BON2C", same: ["sprite"],
    states: ["TNT1 A 2", spawn("ZxLiveCopySrc", 0, 0, 0, asTarget), "TNT1 A -1 A_CopySpriteFrame(AAPTR_TARGET, AAPTR_DEFAULT)"], expect: (r) => r.sprite === "BON2C" },
  // [Doruk-Aksoy] A_SpriteOffset's shift and the view angles A_SetView* set, which world.actors lists as sox, soy and vyaw, vpitch, vroll.
  { cls: "ZxLiveOffset", states: ["TNT1 A 2", "TNT1 A 0 A_SpriteOffset(12, -6)"], what: "sprite offset 12, -6", same: ["sox", "soy"],
    expect: (r) => r.sox === 12 && r.soy === -6 },
  { cls: "ZxLiveView", states: ["TNT1 A 2", "TNT1 A 0 A_SetViewAngle(30)", "TNT1 A 0 A_SetViewPitch(-20)", "TNT1 A 0 A_SetViewRoll(45)"],
    what: "view angles 30, -20, 45", same: ["vyaw", "vpitch", "vroll"], expect: (r) => close(r.vyaw, 30) && close(r.vpitch, -20) && close(r.vroll, 45) },
  // [Doruk-Aksoy] A child sets its master's view angles, a pointer no client holds, so only the server's send reaches them.
  { cls: "ZxLiveViewMaster", states: ["TNT1 A 2", spawn("ZxLiveViewSetter", 0, 0, 0, "SXF_NOCHECKPOSITION|SXF_SETMASTER")],
    defs: actorDef("ZxLiveViewSetter", ["+NOGRAVITY", "+NOINTERACTION"], ["TNT1 A 1", "TNT1 A 0 A_SetViewAngle(-40, 0, AAPTR_MASTER)", "TNT1 A 0 A_SetViewRoll(-15, 0, AAPTR_MASTER)", "TNT1 A -1", "Stop"]),
    what: "view angles -40, 0, -15", same: ["vyaw", "vroll"], expect: (r) => close(r.vyaw, 320) && close(r.vroll, 345) },
  // [Doruk-Aksoy] SPF_FORCECLAMP keeps a non-player's view pitch within UZDoom's 89 degrees.
  { cls: "ZxLiveViewClamp", states: ["TNT1 A 2", "TNT1 A 0 A_SetViewPitch(120, SPF_FORCECLAMP)"], what: "view pitch 89", same: ["vpitch"],
    expect: (r) => close(r.vpitch, 89) },
  // [Doruk-Aksoy] A_SetSpriteAngle and A_SetSpriteRotation, which world.actors lists as sang and srot.
  { cls: "ZxLiveSpriteAngle", props: ["+SPRITEANGLE"], states: ["TNT1 A 2", "TNT1 A 0 A_SetSpriteAngle(225)", "TNT1 A 0 A_SetSpriteRotation(30)"],
    what: "sprite angle 225 and rotation 30", same: ["sang", "srot"], expect: (r) => close(r.sang, 225) && close(r.srot, 30) },
  // [Doruk-Aksoy] A child sets its master's, a pointer no client holds, so only the server's send reaches them.
  { cls: "ZxLiveSpriteMaster", states: ["TNT1 A 2", spawn("ZxLiveSpriteSetter", 0, 0, 0, "SXF_NOCHECKPOSITION|SXF_SETMASTER")],
    defs: actorDef("ZxLiveSpriteSetter", ["+NOGRAVITY", "+NOINTERACTION"], ["TNT1 A 1", "TNT1 A 0 A_SetSpriteRotation(-60, AAPTR_MASTER)", "TNT1 A -1", "Stop"]),
    what: "sprite rotation -60", same: ["srot"], expect: (r) => close(r.srot, -60) },
  // [Doruk-Aksoy] A_SetVisibleRotation's range, which world.actors lists as vang0, vang1, vpit0 and vpit1.
  { cls: "ZxLiveVisible", props: ["+MASKROTATION", "VisibleAngles -45, 45"], states: ["TNT1 A 2", "TNT1 A 0 A_SetVisibleRotation(-10, 20, -30, 40, VRF_NOANGLEEND)"],
    what: "visible range -10..45, -30..40", same: ["vang0", "vang1", "vpit0", "vpit1"],
    expect: (r) => close(r.vang0, -10) && close(r.vang1, 45) && close(r.vpit0, -30) && close(r.vpit1, 40) },
  // [Doruk-Aksoy] A child sets its master's range, a pointer no client holds, so only the server's send reaches it.
  { cls: "ZxLiveVisibleMaster", states: ["TNT1 A 2", spawn("ZxLiveVisibleSetter", 0, 0, 0, "SXF_NOCHECKPOSITION|SXF_SETMASTER")],
    defs: actorDef("ZxLiveVisibleSetter", ["+NOGRAVITY", "+NOINTERACTION"], ["TNT1 A 1", "TNT1 A 0 A_SetVisibleRotation(0, 0, -5, 15, VRF_NOANGLE, AAPTR_MASTER)", "TNT1 A -1", "Stop"]),
    what: "visible pitch -5..15", same: ["vpit0", "vpit1"], expect: (r) => close(r.vpit0, -5) && close(r.vpit1, 15) },
  // [Doruk-Aksoy] What A_ChangeModel and A_SetModelFlag changed, which world.actors lists as mdl: slot 1 hidden with slot 0's frames, BROWN1 as slot 0's skin, USEACTORROLL set.
  // [Doruk-Aksoy] Ours only, since UZDoom keeps A_SetModelFlag out of DECORATE and refuses the whole lump.
  { cls: "ZxLiveModel", fua: true, states: ["TNT1 A 2", 'TNT1 A 0 A_ChangeModel("", 1, "", "", 0, "", "BROWN1", CMDL_HIDEMODEL, 0)', "TNT1 A 0 A_SetModelFlag(MDL_USEACTORROLL)"],
    what: "slot 1 hidden, skin BROWN1, USEACTORROLL", same: ["mdl"], expect: (r) => r.mdl === MODEL_TEXT },
  // [Doruk-Aksoy] An Ice-translated monster morphed with MRF_TRANSFERTRANSLATION, its beast's `row` judged against an unchanged Ice actor's, on every client too.
  { cls: "ZxLiveIceRef", props: ['Translation "Ice"'], states: ["TNT1 A 2"], expect: () => true, what: "the Ice translation", same: ["tr"] },
  { cls: "ZxLiveMorphee", row: "ZxLiveBeast", props: ['Translation "Ice"', "+ISMONSTER", "-COUNTKILL", "Health 100", "Radius 8", "Height 16"],
    defs: actorDef("ZxLiveBeast : MorphedMonster", ["-SOLID", "-COUNTKILL", "Radius 8", "Height 16"]),
    states: ["TNT1 A 2", 'TNT1 A 0 A_Morph("ZxLiveBeast", 35000, MRF_TRANSFERTRANSLATION)'], what: "the morphee's Ice translation", same: ["tr"],
    expect: (r, actors) => r.tr !== 0 && r.tr === actors.find((a) => a.c === "ZxLiveIceRef")?.tr },
];
export const LIVE_SPOT = 50, LIVE_SCRIPT = 1;
export const liveFor = (withFua = true) => LIVE.filter((l) => withFua || !l.fua);

// [Doruk-Aksoy] Every check's actor, its extra actors and both markers, and the live actors; withFua false leaves out what only ours has, for UZDoom.
export function buildDecorate({ withFua = true } = {}) {
  return checksFor(withFua).map((c) => (c.defs || "") + dummy(`ZxPass_${c.id}`) + dummy(`ZxFail_${c.id}`) + checkDecorate(c)).join("")
    + liveFor(withFua).map((l) => (l.defs || "") + actorDef(l.cls, ["+NOGRAVITY", ...(l.props || [])], [...l.states, "TNT1 A -1", "Stop"])).join("");
}

// [Doruk-Aksoy] Where check i stands, on a grid across the room, each facing east.
export function checkSpot(i) {
  const perRow = Math.floor((ROOM_SIZE - SPACING) / SPACING);
  return { x: SPACING + (i % perRow) * SPACING, y: SPACING + 256 + Math.floor(i / perRow) * SPACING };
}

// [Doruk-Aksoy] The ACS the uservaracs check calls (GetUserVariable of user_f and user_i, SetUserVariable of user_h to 2.5), and script 1 spawning the live actors.
export function behavior({ withFua = true } = {}) {
  const strings = [...STRINGS, ...liveFor(withFua).map((l) => l.cls)];
  const get = (name) => [...callFunc(ACSF_GET_USER_VAR, [0, strings.indexOf(name)]), PCD.SETRESULTVALUE, PCD.TERMINATE];
  const spawnLive = liveFor(withFua).flatMap((l) => [...callFunc(ACSF.SpawnSpotForced, [strings.indexOf(l.cls), LIVE_SPOT, 0, 0]), PCD.DROP]);
  return acsScripts([
    { code: get("user_f"), type: SCRIPT.CLOSED, name: "zxgetfloat" },
    { code: get("user_i"), type: SCRIPT.CLOSED, name: "zxgetint" },
    { code: [...callFunc(ACSF_SET_USER_VAR, [0, strings.indexOf("user_h"), 0x28000]), PCD.DROP, PCD.TERMINATE], type: SCRIPT.CLOSED, name: "zxsetfloat" },
    { code: [...spawnLive, PCD.TERMINATE], type: SCRIPT.CLOSED, number: LIVE_SCRIPT },
  ], strings);
}

export function buildMap({ withFua = true } = {}) {
  const m = new UdmfMap();
  m.room(0, 0, ROOM_SIZE, ROOM_HEIGHT, ROOM, () => ({ side: { texturemiddle: "STARTAN2" } }));
  for (const [type, x] of [[1, 128], [2, 256], [3, 384], [4, 512]]) m.thing({ x, y: 64, angle: 90, type });
  checksFor(withFua).forEach((c, i) => {
    const { x, y } = checkSpot(i);
    // [Doruk-Aksoy] The zat check has a 32-high step 64 to 128 east of it.
    if (c.step) m.block(x + 64, y - 32, x + 128, y + 32, { ...ROOM, heightfloor: 32 }, 0);
    // [Doruk-Aksoy] The nobouncesky check has a sky floor 48 to 112 east of it.
    if (c.sky) m.block(x + 48, y - 32, x + 112, y + 32, { ...ROOM, texturefloor: "F_SKY1" }, 0);
    // [Doruk-Aksoy] The slope checks have a floor that Plane_Align on its west line tilts from the room's 0 up to SLOPE_RISE at its east end.
    if (c.slope) m.block(x + SLOPE_X0, y - 32, x + SLOPE_X1, y + 32, { ...ROOM, heightfloor: SLOPE_RISE }, 0, () => ({}), () => ({}),
      (edge) => (edge === "west" ? { special: SPECIAL.Plane_Align, arg0: 1 } : {}));
    m.thing({ x, y, angle: 0, type: FIRST_NUM + CHECKS.indexOf(c) });
  });
  m.thing({ x: 1024, y: 128, angle: 0, type: THING.MapSpot, id: LIVE_SPOT });
  return m;
}

export function buildDecorateUzdoomPk3({ withFua = true } = {}) {
  return pk3([{ name: "maps/MAP01.wad", data: wad(mapLumps("MAP01", buildMap({ withFua }), { behavior: behavior({ withFua }) })) },
    { name: "decorate.txt", data: buildDecorate({ withFua }) }, { name: "cvarinfo.txt", data: CVARINFO }, { name: "mapinfo.txt", data: MAPINFO },
    { name: "menudef.txt", data: MENUDEF }, { name: "gldefs.txt", data: GLDEFS }]);
}

// [Doruk-Aksoy] What is wrong with one world's actors: a check with no marker or a fail marker, and the translation and scale checks read off their rows.
export function judgeWorld(actors, { withFua = true } = {}) {
  const row = (cls) => actors.find((a) => a.c === cls);
  const faults = [];
  for (const c of checksFor(withFua)) {
    faults.push(...judgeMarkers(actors, [c]));
    if (!c.translation && !c.scale) continue;
    // [Doruk-Aksoy] world.actors names a row's translation tr and its scale sx, sy; a field it lacks reads as a fault, not a pass.
    const r = row(checkClass(c));
    if (!r) {
      faults.push(`${c.id}: no row for ${checkClass(c)}`);
      continue;
    }
    if (c.translation === "none" && r.tr !== 0) faults.push(`${c.id}: translation ${r.tr}, not 0`);
    if (c.translation === "class") {
      const twin = row("ZxTransTwin");
      if (!twin) faults.push(`${c.id}: no twin to compare with`);
      else if (r.tr === undefined || r.tr !== twin.tr) faults.push(`${c.id}: translation ${r.tr}, not the class's ${twin.tr}`);
    }
    const same = (a, b) => Math.abs(a - b) <= 1e-6;
    if (c.scale && !(same(r.sx, c.scale[0]) && same(r.sy, c.scale[1]))) faults.push(`${c.id}: scale ${r.sx}x${r.sy}, not ${c.scale.join("x")}`);
  }
  return faults;
}

// [Doruk-Aksoy] Every actor of one instance, those of no network id too, since a single player gives none.
async function worldOf(c) {
  return (await c.rpc("world.actors", { limit: 100000, all: true }))?.actors || [];
}

// [Doruk-Aksoy] The checks finish within a few tics of the map's start.
export const SETTLE_TICS = 70;

// [Doruk-Aksoy] What is wrong with the live actors in one world, and with each against the server's when a server's world is given.
// [Kaori-Chani] A client's world at `level` 3 is judged by each change's `mirror3` where it has one.
export function judgeLive(actors, serverActors = null, { withFua = true, snapshot = false, level = 0, only = null } = {}) {
  const faults = [];
  for (const base of liveFor(withFua).filter((e) => (!snapshot || e.snapshot !== false) && (!only || only.includes(e.cls)))) {
    const l = serverActors && level >= 3 && base.mirror3 ? { ...base, ...base.mirror3 } : base;
    const name = l.row || l.cls;
    const r = actors.find((a) => a.c === name);
    if (!r) { faults.push(`${name}: not held`); continue; }
    const held = l.same ? l.same.map((k) => `${k} ${r[k]}`).join(", ") : `translation ${r.tr}, scale ${r.sx}x${r.sy}`;
    if (!l.expect(r, actors)) faults.push(`${name}: ${held}, not ${l.what}`);
    const s = serverActors && serverActors.find((a) => a.c === name);
    const part = (row, k) => (l.bits && l.bits[k] !== undefined ? row[k] & l.bits[k] : row[k]);
    const differ = s ? (l.same || ["tr", "sx", "sy"]).filter((k) => part(s, k) !== part(r, k)) : [];
    if (serverActors && (!s || differ.length)) faults.push(`${name}: unlike the server's${differ.map((k) => ` (${k} ${r[k]}, server ${s[k]})`).join("")}`);
  }
  return faults;
}

// [Doruk-Aksoy] Script 1's actors finish within a second of being spawned.
async function spawnLive(server) {
  await cap.exec(server, `puke ${LIVE_SCRIPT}`);
  await cap.waitTics(server, SETTLE_TICS);
}

// [Doruk-Aksoy] What is wrong with the NOSAVEGAME actor across a save: there before it, gone after the load, its holder's pointer nulled.
export function judgeSave(before, after) {
  const has = (actors, cls) => actors.some((a) => a.c === cls);
  const faults = [];
  if (!has(before, "ZxNoSaveKid")) faults.push("the NOSAVEGAME actor was gone before the save");
  if (has(before, "ZxNoSaveFreed")) faults.push("the holder lost its pointer before the save");
  if (has(after, "ZxNoSaveKid")) faults.push("the NOSAVEGAME actor came back from the save");
  if (!has(after, "ZxNoSaveHolder")) faults.push("the holder did not come back from the save");
  else if (!has(after, "ZxNoSaveFreed")) faults.push("the holder still points at something after the load");
  return faults;
}

// [Doruk-Aksoy] A save and its load in the same engine, the world read before the save and a few tics after the load.
async function saveAndLoad(c, inst) {
  const file = path.join(os.tmpdir(), `decorateuzdoom-${inst.port || process.pid}.zds`).replace(/\\/g, "/");
  const before = await worldOf(c);
  await cap.exec(c, `save "${file}"`, { quietMs: 600 });
  await cap.exec(c, `load "${file}"`, { quietMs: 600 });
  await cap.waitInLevel(c);
  await cap.waitTics(c, 5);
  const after = await worldOf(c);
  fs.rmSync(file, { force: true });
  return { before, after };
}

// [Doruk-Aksoy] The load warnings a line can be marked for, each by the text the warning holds and the name a fault gives it.
const WARNINGS = { ambiguous: ["Self pointer used in ambiguous context", "ambiguous-self"], sound: ["Unknown sound", "unknown-sound"], colour: ["is not a colour", "not-a-colour"] };

// [Doruk-Aksoy] What is wrong with the load warnings a log holds for decorate.txt: none on a line marked for one, or an ambiguous-self one on a line marked none.
export function judgeWarnings(decorate, log) {
  const text = String(log).replace(/\x1c./g, "");
  const found = [...text.matchAll(/Script warning, "[^"]*decorate\.txt" line (\d+):\s*([^\r\n]*)/g)];
  const warnedOf = (kind) => new Set(found.filter((m) => m[2].includes(WARNINGS[kind][0])).map((m) => Number(m[1])));
  const warned = Object.fromEntries(Object.keys(WARNINGS).map((k) => [k, warnedOf(k)]));
  return String(decorate).split("\n").flatMap((line, i) => {
    const mark = /\/\/ zxwarn (\w+)/.exec(line);
    if (!mark) return [];
    if (WARNINGS[mark[1]] && !warned[mark[1]].has(i + 1)) return [`line ${i + 1} has no ${WARNINGS[mark[1]][1]} warning: ${line.trim()}`];
    if (mark[1] === "none" && warned.ambiguous.has(i + 1)) return [`line ${i + 1} has an ambiguous-self warning it should not: ${line.trim()}`];
    return [];
  });
}

const readLog = (f) => (f && fs.existsSync(f) ? fs.readFileSync(f, "utf8") : "");

export async function judgeLaunch(c, inst, label) {
  await cap.waitTics(c, SETTLE_TICS);
  const faults = judgeWorld(await worldOf(c));
  faults.push(...judgeWarnings(buildDecorate(), readLog(inst.log) + "\n" + readLog(inst.stdioLog)));
  await spawnLive(c);
  faults.push(...judgeLive(await worldOf(c)));
  const { before, after } = await saveAndLoad(c, inst);
  faults.push(...judgeSave(before, after));
  // [Doruk-Aksoy] And the model changes a save keeps.
  faults.push(...judgeLive(after, null, { only: ["ZxLiveModel"] }).map((f) => `after the load, ${f}`));
  return { line: verdict(label, faults, `${CHECKS.length} checks, ${LIVE.length} live changes and a NOSAVEGAME save pass offline`), failed: faults.length ? 1 : 0 };
}

// [Doruk-Aksoy] Each instance holds every check's result from the join, then each client holds what the server changed live.
export async function judgeNetplay(set, label, { config = {} } = {}) {
  const snapshot = (config.serverCvars || {}).fua_snap !== 0;
  const sc = set.server.c;
  const level = Number(config.serverCvars?.fua_snap_nolegacy ?? 0);
  await cap.waitTics(sc, SETTLE_TICS);
  const instances = [["server", sc], ...set.clients.map((cl) => [`${cl.role} player ${cl.player}`, cl.c])];
  const joined = [];
  for (const [name, c] of instances) joined.push([name, judgeWorld(await worldOf(c))]);
  await spawnLive(sc);
  for (const cl of set.clients) await cap.waitTics(cl.c, 10);
  const serverWorld = await worldOf(sc);
  const lines = [];
  let failed = 0;
  for (const [i, [name, c]] of instances.entries()) {
    const faults = [...joined[i][1], ...judgeLive(await worldOf(c), i === 0 ? null : serverWorld, { snapshot: snapshot && i > 0, level })];
    lines.push(verdict(`${label} ${name}`, faults, `${CHECKS.length} checks and ${LIVE.length} live changes pass`));
    if (faults.length) failed++;
  }
  const late = await addClient(set, { role: "latejoin" });
  await cap.waitTics(late.c, 10);
  const lateFaults = judgeLive(await worldOf(late.c), serverWorld, { snapshot, level, only: JOINER_LOOKS });
  lines.push(verdict(`${label} late joiner`, lateFaults, `the ${JOINER_LOOKS.length} looks set before it joined are held`));
  if (lateFaults.length) failed++;
  return { lines, failed };
}

// [Doruk-Aksoy] The live looks an action sets once and nothing resends, which a joiner gets only from the server's joiner sends.
export const JOINER_LOOKS = ["ZxLiveOffset", "ZxLiveView", "ZxLiveViewMaster", "ZxLiveSpriteAngle", "ZxLiveSpriteMaster", "ZxLiveVisible", "ZxLiveVisibleMaster", "ZxLiveModel"];

// [Doruk-Aksoy] Monsters kept offline, since the infighting checks are monsters (none of them moves or attacks).
export const SIDES = [{ name: "vk", launchCvars: { sv_nomonsters: 0 } }];
// [Doruk-Aksoy] The legacy netcode and the snapshot overhaul.
// [Kaori-Chani] And level 3, where a mirror has no legacy copy behind it to draw the models of.
export const CONFIGS = [
  { name: "legacy", players: 1, observers: 1, serverCvars: LEGACY_SERVER_CVARS },
  { name: "snap", players: 1, observers: 1, serverCvars: SNAP_SERVER_CVARS },
  { name: "snap3", players: 1, observers: 1,
    serverCvars: { ...SNAP_SERVER_CVARS, fua_snap_nolegacy: 3 } }];

// [Doruk-Aksoy] What is wrong with UZDoom's log of the checks it shares with ours, each check logging its verdict.
export const judgeUzdoomLog = (log) => judgeLogVerdicts(log, checksFor(false));

// [Doruk-Aksoy] The shared checks in UZDoom, judged by its log since no world rpc reaches it.
export function runInUzdoom({ dir = fs.mkdtempSync(path.join(os.tmpdir(), "decorateuzdoom-uz-")), run = runUzdoom } = {}) {
  const file = path.join(dir, "decorateuzdoom-uz.pk3");
  fs.writeFileSync(file, buildDecorateUzdoomPk3({ withFua: false }));
  const log = run({ pk3: file, map: "MAP01", chain: `wait ${SETTLE_TICS};quit`, dir: path.join(dir, "run"), timeoutMs: 90000 });
  const faults = [...judgeUzdoomLog(log), ...judgeWarnings(buildDecorate({ withFua: false }), log)];
  return { line: verdict("uzdoom", faults, `${checksFor(false).length} shared checks pass in UZDoom`), failed: faults.length ? 1 : 0 };
}

if (process.argv.includes("--uzdoom") && isMain(import.meta.url)) {
  const r = runInUzdoom();
  console.log(r.line);
  process.exit(r.failed ? 1 : 0);
} else {
  runScenarioIfMain(import.meta.url, () => ({ name: "decorateuzdoom", wad: buildDecorateUzdoomPk3(), maps: ["MAP01"], sides: SIDES, configs: CONFIGS,
    judgeLaunch, judgeNetplay }), compareOfflineAndOnline);
}
