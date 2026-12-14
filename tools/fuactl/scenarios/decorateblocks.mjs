// [Doruk-Aksoy] UZDoom's anonymous-function blocks in DECORATE frames (features/decorate-blocks): exit 0 when every check actor's block reaches its pass marker,
// a block's spawns are made once, and a player's weapon and items run their blocks, offline, on a server and on each of its clients, in legacy and snapshot netcode.
//
// usage:  node scenarios/decorateblocks.mjs [--uzdoom [--uzdoom-backend gl|vulkan]]   (--uzdoom runs the checks ours shares with UZDoom in a UZDoom build instead, on OpenGL by default)
import fs from "node:fs";
import os from "node:os";
import path from "node:path";
import { UdmfMap, wad, mapLumps, pk3 } from "../src/udmf.mjs";
import { acsScripts, callFunc, ACSF, PCD, SCRIPT, SCRIPTF } from "../src/acs.mjs";
import { runScenarioIfMain, compareOfflineAndOnline, isMain } from "../src/template.mjs";
import { runUzdoom, parityUzdoomBackend, uzdoomEntered } from "../src/uzdoom.mjs";
import * as cap from "../src/capture.mjs";
import { SNAP_SERVER_CVARS, LEGACY_SERVER_CVARS } from "../src/netplay.mjs";
import { THING, SPECIAL } from "../src/doomnums.mjs";
import { launchInstance, stopInstance, exited, fatalFromLog } from "../src/launch.mjs";
import { actorDef } from "../src/decoratechecks.mjs";
import { count } from "./decorateweapons.mjs";

const ROOM = { heightfloor: 0, heightceiling: 256, texturefloor: "FLOOR4_8", textureceiling: "CEIL3_5", lightlevel: 192 };
export const ROOM_SIZE = 2048, SPACING = 192, FIRST_NUM = 31500;
// [Doruk-Aksoy] Every check's user variables, so any block may use them.
const VARS = ["var int user_i;", "var int user_j;", "var int user_k;", "var float user_f;", "var int user_a[4];"];
const PASS = 'return state("Passed");', FAIL = 'return state("Failed");';
// [Doruk-Aksoy] A frame whose action is the block; every block that returns a state returns one on every path, as UZDoom requires.
const block = (body) => `TNT1 A 0 { ${body} }`;
// [Doruk-Aksoy] How many of each class a check's block spawns, which every instance must hold exactly.
export const KIDS = { ZxBlockKid: 3, ZxBlockKidIf: 1, ZxBlockSpecialKid: 1 };
// [Doruk-Aksoy] The spawn number Thing_SpawnNoFog makes ZxBlockSpecialKid by.
export const SPECIAL_KID_ID = 250;
const kid = (cls) => `A_SpawnItemEx("${cls}", 0, 0, 0, 0, 0, 0, 0, SXF_NOCHECKPOSITION);`;
// [Doruk-Aksoy] The loop budget a block runs out of (blocks_compute.h kBlockLoopBudget).
export const LOOP_BUDGET = 1 << 20;

// [Doruk-Aksoy] Each check: its states (ending at Passed, or falling to Failed), its properties, extra actors, and fua when only ours has it.
export const CHECKS = [
  { id: "ifelse", what: "if, else if and else", states: [block(`if (1 > 2) { ${FAIL} } else if (2 > 1) { ${PASS} } else { ${FAIL} }`)] },
  { id: "while", what: "while", states: [block(`user_i = 0; while (user_i < 10) { user_i++; } if (user_i == 10) { ${PASS} } ${FAIL}`)] },
  { id: "dowhile", what: "do-while, running its body once whatever its condition", states: [block(`user_i = 0; do { user_i += 3; } while (user_i < 10); user_j = 0; do { user_j++; } while (false); if (user_i == 12 && user_j == 1) { ${PASS} } ${FAIL}`)] },
  { id: "for", what: "for", states: [block(`user_j = 0; for (user_i = 0; user_i < 5; user_i++) { user_j += user_i; } if (user_j == 10 && user_i == 5) { ${PASS} } ${FAIL}`)] },
  { id: "breakcontinue", what: "break and continue",
    states: [block(`user_j = 0; for (user_i = 0; user_i < 100; user_i++) { if (user_i % 2 == 0) { continue; } if (user_i > 7) { break; } user_j += user_i; } if (user_j == 16 && user_i == 9) { ${PASS} } ${FAIL}`)] },
  { id: "nested", what: "a break leaving only the inner of two loops",
    states: [block(`user_k = 0; for (user_i = 0; user_i < 3; user_i++) { for (user_j = 0; user_j < 10; user_j++) { if (user_j == 2) { break; } user_k++; } } if (user_k == 6) { ${PASS} } ${FAIL}`)] },
  { id: "returnjump", what: "return of an action's jump", states: [block('return A_Jump(256, "Passed");')] },
  { id: "barejump", what: "an action's jump not returned is not taken", states: [block('A_Jump(256, "Failed");'), "Goto Passed"] },
  // [Doruk-Aksoy] UZDoom's void and bool actions that take a state set it themselves, so their jump is taken unreturned, and A_Overlay gives false without a player.
  { id: "directjump", what: "an action that sets its state itself, and A_Overlay's and A_ClearOverlays' results without a player",
    states: [block('if (!A_Overlay(5, "Failed") && A_ClearOverlays(0, 0, true) == 0) { A_CountdownArg(0, "Passed"); }'), "Goto Failed"] },
  // [Doruk-Aksoy] An MBF21 jump, which our DECORATE takes a label for and UZDoom's does not, jumps unreturned as UZDoom's SetState does.
  { id: "mbfjump", what: "an MBF21 jump taken unreturned", fua: true, states: [block('MBF21_JumpIfHealthBelow("Passed", 1000000);'), "Goto Failed"] },
  { id: "offsetjump", what: "return of a jump by a frame offset", states: [block("return A_Jump(256, 1);"), "Goto Failed", "TNT1 A 0", "Goto Passed"] },
  { id: "compound", what: "every compound assignment",
    states: [block(`user_i = 7; user_i *= 3; user_i -= 1; user_i /= 4; user_i %= 3; user_i <<= 4; user_i >>= 1; user_i |= 1; user_i &= 13; user_i ^= 6; user_i += 2; if (user_i == 9) { ${PASS} } ${FAIL}`)] },
  { id: "incdec", what: "++ and -- before and after a variable",
    states: [block(`user_i = 5; user_j = user_i++; user_k = ++user_i; if (user_j == 5 && user_k == 7 && user_i == 7) { user_j = user_i--; user_k = --user_i; if (user_j == 7 && user_k == 5) { ${PASS} } } ${FAIL}`)] },
  { id: "array", what: "a user array's elements assigned, compounded and incremented",
    states: [block(`for (user_i = 0; user_i < 4; user_i++) { user_a[user_i] = user_i * user_i; } user_a[1] += 10; if (user_a[3] == 9 && user_a[1] == 11 && user_a[2]++ == 4 && user_a[2] == 5) { ${PASS} } ${FAIL}`)] },
  { id: "float", what: "a float variable, and a float stored in an int", states: [block(`user_f = 1.5; user_f *= 3; user_f -= 0.25; user_i = 7.9; if (abs(user_f - 4.25) < 0.001 && user_i == 7) { ${PASS} } ${FAIL}`)] },
  { id: "ternary", what: "an assignment of a conditional", states: [block(`user_j = 2; user_i = user_j > 1 ? 30 : 40; if (user_i == 30) { ${PASS} } ${FAIL}`)] },
  { id: "noparens", what: "actions called without their parentheses", states: [block(`A_Stop; A_FaceTarget; ${PASS}`)] },
  { id: "empty", what: "an empty block, no action", states: ["TNT1 A 0 {}", "Goto Passed"] },
  { id: "nextline", what: "a block opened on the line after its frame", states: ["TNT1 A 0", `{ ${PASS} }`] },
  { id: "setuservar", what: "an action's write read back in the same block", states: [block(`A_SetUserVar("user_i", 4); if (user_i == 4) { ${PASS} } ${FAIL}`)] },
  { id: "nativeread", what: "a native field read", props: ["Health 77"], states: [block(`if (health == 77) { ${PASS} } ${FAIL}`)] },
  // [Doruk-Aksoy] Fields every machine writes as A_SetAngle, A_SetPitch and A_SetRoll do, a pitch up reading back negative.
  { id: "nativefield", what: "native angle, pitch and roll assigned and compounded",
    states: [block(`angle = 90; angle += 45; pitch = -10; pitch *= 0.5; roll = 20; roll += 10; if (abs(angle - 135) < 0.01 && abs(pitch + 5) < 0.01 && abs(roll - 30) < 0.01) { ${PASS} } ${FAIL}`)] },
  // [Doruk-Aksoy] UZDoom's writable members, written as they are, compounded and incremented, args elements among them, one by an index run once.
  { id: "memberwrite", what: "native members assigned, compounded and incremented",
    states: [block(`speed = 12; speed *= 2; gravity = 0.25; mass = 300; mass += 50; accuracy = 7; accuracy++; args[2] = 9; args[2] += 1; special = 80; health = 500; health -= 100; reactiontime = 3; score = 42; user_i = 1; args[user_i++] = 4; if (user_i == 2 && args[1] == 4 && abs(speed - 24) < 0.01 && abs(gravity - 0.25) < 0.01 && mass == 350 && accuracy == 8 && args[2] == 10 && special == 80 && health == 400 && reactiontime == 3 && score == 42) { ${PASS} } ${FAIL}`)] },
  // [Doruk-Aksoy] Bounce factors written on one actor, whose twin of the same class, spawned after, still holds the class's.
  { id: "bounceown", what: "bounce factors written on one actor and not its class",
    states: [block(`if (!IsPointerEqual(AAPTR_MASTER, AAPTR_NULL)) { return state("Twin"); } bouncefactor = 0.25; wallbouncefactor *= 0.5; A_SpawnItemEx("ZxBlk_bounceown", 0, 0, 0, 0, 0, 0, 0, SXF_NOCHECKPOSITION | SXF_SETMASTER); if (abs(bouncefactor - 0.25) < 0.01 && abs(wallbouncefactor - 0.375) < 0.01) { ${PASS} } ${FAIL}`),
      "Twin:", "TNT1 A 1", block(`if (abs(bouncefactor - 0.7) < 0.01 && abs(wallbouncefactor - 0.75) < 0.01) { return state("Null"); } ${FAIL}`)] },
  { id: "barename", what: "a cvar and a class named by a bare word", states: [block(`if (GetCVar(sv_gravity) > 0 && GetCVar(sv_gravity) == GetCVar("sv_gravity") && CountInv(Clip) == 0 && CheckClass(Actor, AAPTR_DEFAULT, true) && !CheckClass(DoomImp) && CheckClass("Actor", 0, 1)) { ${PASS} } ${FAIL}`)] },
  { id: "statetruth", what: "a jump's state as a truth value", states: [block(`if (!A_Jump(0, "Failed") && A_Jump(256, "Null") && (A_Jump(256, "Null") ? 1 : 0) == 1) { ${PASS} } ${FAIL}`)] },
  { id: "casts", what: "bool(), int() and float() casts", states: [block(`user_i = int(2.7); user_f = float(3) / 2; if (user_i == 2 && abs(user_f - 1.5) < 0.001 && bool(5) == 1 && bool(0) == 0) { ${PASS} } ${FAIL}`)] },
  { id: "spawnloop", what: "a spawn in a loop, three times", states: [block(`for (user_i = 0; user_i < 3; user_i++) { ${kid("ZxBlockKid")} } ${PASS}`)] },
  { id: "actionresult", what: "an action's success as a value", states: [block(`if (${kid("ZxBlockKidIf").slice(0, -1)}) { ${PASS} } ${FAIL}`)] },
  // [Doruk-Aksoy] A CustomInventory's Pickup block returning false refuses the item, and one returning nothing takes it.
  { id: "pickupresult", what: "a Pickup block's result",
    defs: actorDef("ZxBlockRefuse : CustomInventory", [], ["TNT1 A -1", "Stop", "Pickup:", "TNT1 A 0 { return false; }", "Stop"])
      + actorDef("ZxBlockAccept : CustomInventory", [], ["TNT1 A -1", "Stop", "Pickup:", 'TNT1 A 0 { A_GiveInventory("ZxBlockAcceptMark"); }', "Stop"])
      + actorDef("ZxBlockAcceptMark : Inventory"),
    states: [block(`if (A_GiveInventory("ZxBlockRefuse")) { ${FAIL} } if (!A_GiveInventory("ZxBlockAccept")) { ${FAIL} } if (CountInv("ZxBlockAcceptMark") == 1) { ${PASS} } ${FAIL}`)] },
  // [Doruk-Aksoy] P_Thing_Spawn spawns on a client too, so a client that ran the special would hold a kid of its own.
  { id: "special", what: "line specials called as functions, on the server alone",
    states: [block(`Thing_ChangeTID(0, 4321); Thing_SpawnNoFog(0, ${SPECIAL_KID_ID}, 0, 0); if (tid == 4321) { ${PASS} } ${FAIL}`)] },
  // [Doruk-Aksoy] A line of two frames runs its block on each, and a jump offset counts from the line's first frame, as UZDoom's StateIndex does.
  { id: "multioffset", what: "a jump offset on a line of two frames, counted from its first",
    states: ["TNT1 AB 0 { user_i++; if (user_i == 1) { return A_Jump(256, 1); } return A_Jump(256, 2); }", "TNT1 A 0", "Goto Passed", "TNT1 A 0", "Goto Failed"] },
  { id: "multistateindex", what: "state(N) on a line of two frames, counted from its first",
    states: ["TNT1 AB 0 { user_k++; if (user_k == 1) { return state(1); } return state(2); }", "TNT1 A 0", "Goto Passed", "TNT1 A 0", "Goto Failed"] },
  { id: "multiframe", what: "a block run once for each frame of its line", states: ["TNT1 AB 0 { user_j++; }", block(`if (user_j == 2) { ${PASS} } ${FAIL}`)] },
  // [Doruk-Aksoy] UZDoom folds an if with nothing on either side away, its condition with it.
  { id: "emptyif", what: "an if with nothing on either side, its condition never run", defs: actorDef("ZxBlockTok : Inventory", ["Inventory.MaxAmount 5"]),
    states: [block(`if (A_GiveInventory("ZxBlockTok")) { } if (A_GiveInventory("ZxBlockTok")) { } else { } if (CountInv("ZxBlockTok") == 0) { ${PASS} } ${FAIL}`)] },
  { id: "shortcircuit", what: "&& and || leaving their right side unrun", defs: actorDef("ZxBlockScTok : Inventory", ["Inventory.MaxAmount 5"]),
    states: [block(`user_j = 0; if (false && A_GiveInventory("ZxBlockScTok")) { user_j = 5; } if (true || A_GiveInventory("ZxBlockScTok")) { user_j++; } if (CountInv("ZxBlockScTok") == 0 && user_j == 1) { ${PASS} } ${FAIL}`)] },
  { id: "returnloop", what: "a return from inside a loop", states: [block(`for (user_i = 0; user_i < 10; user_i++) { if (user_i == 2) { ${PASS} } } ${FAIL}`)] },
  { id: "forparts", what: "for with no parts and with a condition only",
    states: [block(`user_i = 0; for (;;) { user_i++; if (user_i >= 3) { break; } } user_j = 0; for (; user_j < 4;) { user_j++; } if (user_i == 3 && user_j == 4) { ${PASS} } ${FAIL}`)] },
  { id: "keywordcase", what: "keywords in any case, as UZDoom's scanner compares them", states: [block(`user_i = 0; WHILE (user_i < 2) { user_i++; } IF (user_i == 2) { RETURN state("Passed"); } ELSE { ${FAIL} }`)] },
  { id: "comments", what: "line and block comments inside a block", states: [`TNT1 A 0 {\n// a line comment\nuser_i = 4; /* another */\nif (user_i == 4) { ${PASS} } ${FAIL} }`] },
  { id: "barereturn", what: "a bare return leaving the block's later statements unrun", states: ["TNT1 A 0 { user_i = 1; return; user_i = 2; }", block(`if (user_i == 1) { ${PASS} } ${FAIL}`)] },
  { id: "runtimeoffset", what: "a jump offset computed when the block runs", states: [block("user_i = 1; return A_Jump(256, user_i + 1);"), "TNT1 A 0", "Goto Failed", "TNT1 A 0", "Goto Passed"] },
  { id: "framekeywords", what: "Bright, Fast and Offset before a block", states: [`TNT1 A 0 Bright Fast Offset(1, 2) { ${PASS} }`] },
  // [Doruk-Aksoy] UZDoom's VM never stops a loop, so only ours runs it.
  { id: "loopbudget", what: "an endless loop stopped at the budget", fua: true,
    states: [block("user_i = 0; while (true) { user_i++; }"), block(`if (user_i == ${LOOP_BUDGET}) { ${PASS} } ${FAIL}`)] },
];

// [Doruk-Aksoy] An actor whose block writes the fields the server sends (alpha and scale, as A_SetRenderStyle and A_SetScale send them) and its angle, which every instance must hold as written.
export const LOOKS = { cls: "ZxBlockLooks", num: FIRST_NUM + 200, at: { x: 1024, y: 1600 }, want: { alpha: 0.5, sx: 2, sy: 3, angle: 135 } };
// [Doruk-Aksoy] An actor whose block writes every member the server sends a client by its own command, each of which every instance must hold as written.
export const FIELDS = { cls: "ZxBlockFields", num: FIRST_NUM + 201, at: { x: 1024, y: 1800 },
  want: { health: 321, hgt: 40, grav: 0.5, clip: 3, thru: 5, "members.speed": 10, "members.friction": 0.5, "members.step": 30, "members.drop": 40,
    "members.special": 80, "members.react": 3, "members.args.1": 8, "members.bounce": 0.25,
    "members.wallbounce": 0.5 } };
// [Kaori-Chani] An actor whose block sets its special and which then dies, clearing it with no
// command, so every instance the snapshot holds it on must hold none.
export const CORPSE = { cls: "ZxBlockCorpse", num: FIRST_NUM + 202, at: { x: 1280, y: 1800 },
  want: { "members.special": 0 }, snapOnly: true };
export const CORPSE_TICS = 10;
// [Doruk-Aksoy] Each actor every instance must hold with its written fields, judged by world.actors' keys (a dotted one inside its members).
export const HELD = [LOOKS, FIELDS, CORPSE];
const HELD_DECORATE = actorDef(LOOKS.cls, ["+NOGRAVITY"], ["TNT1 A 2", "TNT1 A 0 { alpha = 0.5; scalex *= 2; scaley = 3; angle = 90; angle += 45; }", "TNT1 A -1", "Stop"], LOOKS.num)
  + actorDef(FIELDS.cls, ["+NOGRAVITY"], ["TNT1 A 2", "TNT1 A 0 { health = 321; height = 40; "
    + "gravity = 0.5; floorclip = 3; thrubits = 5; speed = 9; speed += 1; friction = 0.5; "
    + "maxstepheight = 30; maxdropoffheight = 40; special = 80; args[1] = 7; args[1]++; "
    + "reactiontime = 3; bouncefactor = 0.25; wallbouncefactor = 0.5; }", "TNT1 A -1", "Stop"],
    FIELDS.num)
  // [Kaori-Chani] Held after A_Die, which a legacy client skips, so its copy waits for the death.
  + actorDef(CORPSE.cls, ["+NOGRAVITY", "+SHOOTABLE", "Health 10"], ["TNT1 A 2",
    `TNT1 A ${CORPSE_TICS} { special = ${SPECIAL.Thing_Activate}; }`, "TNT1 A 0 A_Die",
    "TNT1 A -1", "Death:", "TNT1 A -1", "Stop"], CORPSE.num);
const pick = (a, key) => key.split(".").reduce((o, k) => (o == null ? undefined : o[k]), a);

export const checkClass = (c) => `ZxBlk_${c.id}`;
export const checksFor = (withFua = true) => CHECKS.filter((c) => withFua || !c.fua);
const dummy = (name) => actorDef(name, ["+NOGRAVITY", "+NOINTERACTION"]);
const markerState = (kind, id) => [`TNT1 A 0 A_Log("zxcheck ${id} ${kind.toLowerCase()}")`, `TNT1 A 0 A_SpawnItemEx("Zx${kind}_${id}", 0, 0, 0, 0, 0, 0, 0, SXF_NOCHECKPOSITION)`, "TNT1 A -1", "Stop"];
const endsSequence = (st) => /^(Stop|Loop|Wait|Fail|Goto\b)/.test(st);

// [Doruk-Aksoy] A check's actor: two tics to let the map settle, its states, then Failed unless they reached Passed.
export function checkDecorate(c) {
  const fallThrough = endsSequence(c.states[c.states.length - 1]) ? [] : ["Goto Failed"];
  return actorDef(checkClass(c), [...VARS, "+NOGRAVITY", ...(c.props || [])],
    ["TNT1 A 2", ...c.states, ...fallThrough, "Passed:", ...markerState("Pass", c.id), "Failed:", ...markerState("Fail", c.id)], FIRST_NUM + CHECKS.indexOf(c));
}

// [Doruk-Aksoy] The player's items, each run through a NET script that gives it: a weapon whose Fire block returns a state, one whose block returns an action's jump,
// and items whose Use blocks keep the item (false), spend it (nothing) and jump within it.
export const GIVES = ["ZxBlockGun", "ZxJumpGun", "ZxBlockKeep", "ZxBlockSpend", "ZxBlockHop"];
export const giveScript = (cls) => GIVES.indexOf(cls) + 1;
const weapon = (name, fire, more) => `actor ${name} : Weapon
{
\tWeapon.SelectionOrder 2700
\tWeapon.AmmoUse 0
\t+WEAPON.NOAUTOFIRE
\tStates
\t{
\tSpawn:
\t\tPISG A -1
\t\tStop
\tSelect:
\t\tPISG A 1 A_Raise
\t\tLoop
\tDeselect:
\t\tPISG A 1 A_Lower
\t\tLoop
\tReady:
\t\tPISG A 1 A_WeaponReady
\t\tLoop
\tFire:
\t\t${fire}
\t\tGoto Ready
${Object.entries(more).map(([label, st]) => `\t${label}:\n\t\t${st}\n\t\tGoto Ready\n`).join("")}\t}
}
`;
const usable = (name, use, more = {}) => `actor ${name} : CustomInventory
{
\t+INVENTORY.INVBAR
\tStates
\t{
\tUse:
\t\t${use}
\t\tStop
${Object.entries(more).map(([label, st]) => `\t${label}:\n\t\t${st}\n\t\tStop\n`).join("")}\t}
}
`;
const mark = (name) => actorDef(`${name} : Inventory`, ["Inventory.MaxAmount 10"]);
export const PLAYER_DECORATE = ["ZxShotMark", "ZxShotDone", "ZxJumpDone", "ZxJumpMissed", "ZxKeepMark", "ZxSpendMark", "ZxHopMark", "ZxHopMissed"].map(mark).join("")
  + weapon("ZxBlockGun", 'PISG A 4 { A_GiveInventory("ZxShotMark"); if (CountInv("ZxShotMark") > 0) { return state("Shot"); } return state("Ready"); }',
    { Shot: 'PISG A 1 A_GiveInventory("ZxShotDone")' })
  + weapon("ZxJumpGun", 'PISG A 4 { A_Jump(256, "Missed"); return A_Jump(256, "Jumped"); }',
    { Jumped: 'PISG A 1 A_GiveInventory("ZxJumpDone")', Missed: 'PISG A 1 A_GiveInventory("ZxJumpMissed")' })
  + usable("ZxBlockKeep", 'TNT1 A 0 { A_GiveInventory("ZxKeepMark"); return false; }')
  + usable("ZxBlockSpend", 'TNT1 A 0 { A_GiveInventory("ZxSpendMark"); }')
  + usable("ZxBlockHop", 'TNT1 A 0 { A_Jump(256, "Missed"); return A_Jump(256, "Hop"); }',
    { Hop: 'TNT1 A 0 A_GiveInventory("ZxHopMark")', Missed: 'TNT1 A 0 A_GiveInventory("ZxHopMissed")' });

// [Doruk-Aksoy] Every check's actor, its extra actors and both markers, the spawned kids, and the player's items.
export function buildDecorate({ withFua = true } = {}) {
  return checksFor(withFua).map((c) => (c.defs || "") + dummy(`ZxPass_${c.id}`) + dummy(`ZxFail_${c.id}`) + checkDecorate(c)).join("")
    + Object.keys(KIDS).filter((k) => k !== "ZxBlockSpecialKid").map(dummy).join("")
    + actorDef("ZxBlockSpecialKid", ["+NOGRAVITY", "+NOINTERACTION", `SpawnID ${SPECIAL_KID_ID}`]) + PLAYER_DECORATE + HELD_DECORATE;
}

// [Doruk-Aksoy] Where check i stands, on a grid across the room, each facing east.
export function checkSpot(i) {
  const perRow = Math.floor((ROOM_SIZE - SPACING) / SPACING);
  return { x: SPACING + (i % perRow) * SPACING, y: SPACING + 256 + Math.floor(i / perRow) * SPACING };
}

export function buildMap({ withFua = true } = {}) {
  const m = new UdmfMap();
  m.room(0, 0, ROOM_SIZE, ROOM_SIZE, ROOM, () => ({ side: { texturemiddle: "STARTAN2" } }));
  for (const [type, x] of [[1, 128], [2, 256], [3, 384], [4, 512]]) m.thing({ x, y: 64, angle: 90, type });
  checksFor(withFua).forEach((c, i) => m.thing({ ...checkSpot(i), angle: 0, type: FIRST_NUM + CHECKS.indexOf(c) }));
  m.thing({ x: 1024, y: 128, angle: 0, type: THING.MapSpot, id: LIVE_SPOT });
  for (const h of HELD) m.thing({ ...h.at, angle: 0, type: h.num });
  return m;
}

// [Doruk-Aksoy] Script LIVE_SCRIPT spawns every check again at the LIVE_SPOT map spot, once the clients are in, so each client runs their blocks itself.
export const LIVE_SPOT = 60, LIVE_SCRIPT = 40;
export function behavior({ withFua = true } = {}) {
  const strings = [...GIVES, ...checksFor(withFua).map(checkClass), ...HELD.map((h) => h.cls)];
  const respawn = [...checksFor(withFua).map(checkClass), ...HELD.map((h) => h.cls)].flatMap((cls) => [...callFunc(ACSF.SpawnSpotForced, [strings.indexOf(cls), LIVE_SPOT, 0, 0]), PCD.DROP]);
  return acsScripts([...GIVES.map((cls, i) => ({ code: [PCD.PUSHNUMBER, i, PCD.PUSHNUMBER, 1, PCD.GIVEINVENTORY, PCD.TERMINATE],
    number: giveScript(cls), type: SCRIPT.CLOSED, flags: SCRIPTF.NET })), { code: [...respawn, PCD.TERMINATE], type: SCRIPT.CLOSED, number: LIVE_SCRIPT }], strings);
}

export function buildDecorateBlocksPk3({ withFua = true } = {}) {
  return pk3([{ name: "maps/MAP01.wad", data: wad(mapLumps("MAP01", buildMap({ withFua }), { behavior: behavior({ withFua }) })) },
    { name: "decorate.txt", data: buildDecorate({ withFua }) }]);
}

// [Doruk-Aksoy] What is wrong with one world's actors once each check has run `runs` times: a fail marker, too few pass markers, and a kid class held other than as many times as its blocks spawn it.
// [Kaori-Chani] snap false leaves a snapOnly actor's fields unjudged, as a legacy client held them.
export function judgeWorld(actors, { withFua = true, runs = 1, snap = true } = {}) {
  const held = (cls) => actors.filter((a) => a.c === cls).length;
  const faults = [];
  for (const c of checksFor(withFua)) {
    if (held(`ZxFail_${c.id}`)) faults.push(`${c.id} (${c.what}) failed`);
    else if (held(`ZxPass_${c.id}`) !== runs) faults.push(`${c.id} (${c.what}) left ${held(`ZxPass_${c.id}`)} pass markers, not ${runs}`);
  }
  for (const [cls, n] of Object.entries(KIDS)) {
    if (held(cls) !== n * runs) faults.push(`${held(cls)} ${cls}, not ${n * runs}`);
  }
  for (const h of HELD) {
    if (held(h.cls) !== runs) faults.push(`${held(h.cls)} ${h.cls}, not ${runs}`);
    if (h.snapOnly && !snap) continue;
    for (const a of actors.filter((x) => x.c === h.cls)) {
      const off = Object.entries(h.want).filter(([k, v]) => !(Math.abs(pick(a, k) - v) < 0.01));
      if (off.length) faults.push(`${h.cls} holds ${off.map(([k, v]) => `${k} ${pick(a, k)}, not ${v}`).join(", ")}`);
    }
  }
  return faults;
}

// [Doruk-Aksoy] Each player step: the console commands that play it, and the items whose counts it then judges.
const giveAndUse = (cls) => [`puke ${giveScript(cls)}`, "wait 10", `use ${cls}`, "wait 15"];
const fire = (cls) => [`puke ${giveScript(cls)}`, "wait 10", `use ${cls}`, "wait 60", "+attack;wait 3;-attack", "wait 30"];
export const STEPS = [
  { id: "weaponstate", what: "a Fire block's returned state", play: fire("ZxBlockGun"), marks: { ZxShotMark: 1, ZxShotDone: 1 } },
  { id: "weaponjump", what: "a Fire block takes the jump it returns and not the one it drops", play: fire("ZxJumpGun"), marks: { ZxJumpDone: 1, ZxJumpMissed: 0 } },
  { id: "usekeep", what: "a Use block returning false keeps its item", play: giveAndUse("ZxBlockKeep"), marks: { ZxBlockKeep: 1, ZxKeepMark: 1 } },
  { id: "usespend", what: "a Use block returning nothing spends its item", play: giveAndUse("ZxBlockSpend"), marks: { ZxBlockSpend: 0, ZxSpendMark: 1 } },
  { id: "usejump", what: "a Use block takes the jump it returns and not the one it drops", play: giveAndUse("ZxBlockHop"), marks: { ZxHopMark: 1, ZxHopMissed: 0 } },
];

// [Doruk-Aksoy] What is wrong with a step's printinv listing, naming each count read, or null.
export function stepFault(step, inv) {
  const wrong = Object.entries(step.marks).filter(([cls, n]) => count(inv, cls) !== n);
  return wrong.length ? `${step.id} (${step.what}; ${wrong.map(([cls, n]) => `${cls} ${count(inv, cls)}, not ${n}`).join(", ")})` : null;
}

const verdict = (label, faults, pass) => (faults.length ? `FAIL ${label}: ${faults.join("; ")}` : `PASS ${label}: ${pass}`);

// [Doruk-Aksoy] Plays every step on the player's own instance, a press held for exact tics by the console's own wait.
async function playSteps(c) {
  await cap.exec(c, "switchonpickup 0");
  const faults = [];
  for (const step of STEPS) {
    for (const cmd of step.play) {
      const wait = /^wait (\d+)$/.exec(cmd);
      if (wait) await cap.waitTics(c, Number(wait[1]));
      else await cap.exec(c, cmd);
    }
    const fault = stepFault(step, await cap.exec(c, "printinv", { quietMs: 400 }));
    if (fault) faults.push(fault);
  }
  return faults;
}

// [Doruk-Aksoy] Every actor of one instance, those of no network id too, since a single player gives none.
async function worldOf(c) {
  return (await c.rpc("world.actors", { limit: 100000, all: true, members: true }))?.actors || [];
}

// [Doruk-Aksoy] The checks finish within a few tics of the map's start.
export const SETTLE_TICS = 70;

// [Doruk-Aksoy] Blocks that stop the load, each with the message it must stop with (uzdoomError where UZDoom words it otherwise); a fua one UZDoom loads.
export const REFUSALS = [
  // [Doruk-Aksoy] A member UZDoom keeps read-only, which ours names the action that writes it for.
  { id: "readonly", what: "a read-only native member", states: ["TNT1 A 0 { x = 5; }"], error: "'x' is read-only; use A_Warp", uzdoomError: "Expression must be a modifiable value" },
  { id: "breakoutside", what: "a break outside a loop", states: ["TNT1 A 0 { break; }"], error: "'break' outside of a loop" },
  { id: "continueoutside", what: "a continue outside a loop", states: ["TNT1 A 0 { continue; }"], error: "'continue' outside of a loop" },
  { id: "somepaths", what: "a state returned on some paths and the end reached on others", states: ['TNT1 A 0 { if (health > 0) { return state("Spawn"); } }'], error: "Return type mismatch" },
  { id: "barereturn", what: "a bare return beside a returned state", states: ['TNT1 A 0 { if (health > 0) { return; } return state("Spawn"); }'], error: "Return type mismatch" },
  { id: "unknownname", what: "a name nothing declares, read in a block", states: ['TNT1 A 0 { if (zxnothing) { A_Log("x"); } }'], error: "Unknown identifier 'zxnothing'" },
  // [Doruk-Aksoy] A constant index past a user array, written in a block or read in an expression, which UZDoom refuses at load.
  { id: "constindexwrite", what: "a block writing a constant index past its array", props: ["var int user_a[3];"], states: ["TNT1 A 0 { user_a[3] = 1; }"], error: "Array index out of bounds" },
  { id: "constindexread", what: "an expression reading a constant index past its array", props: ["var int user_a[3];"], states: ["TNT1 A 0 A_JumpIf(user_a[3] == 1, 1)"], error: "Array index out of bounds" },
];
export const refusalsFor = (withFua = true) => REFUSALS.filter((r) => withFua || !r.fua);
export const refusalDecorate = (r) => actorDef(`ZxRefusal_${r.id}`, ["+NOGRAVITY", ...(r.props || [])], [...r.states, "TNT1 A -1", "Stop"]);
export const refusalPk3 = (r) => pk3([{ name: "decorate.txt", data: refusalDecorate(r) }]);

// [Doruk-Aksoy] What is wrong with a refusal's launch, from its log and whether the load stopped: it went on, or it stopped without the message.
export function refusalFault(r, log, stopped) {
  if (!stopped) return `${r.id} (${r.what}) did not stop the load`;
  // [Doruk-Aksoy] A field prints in the case the engine's name table first saw it, so case is ignored.
  return String(log).toLowerCase().includes(r.error.toLowerCase()) ? null : `${r.id} (${r.what}) stopped the load without "${r.error}"`;
}

// [Doruk-Aksoy] Launches each refusal's pk3 on `port` in turn, waits for its fatal error, and quits it by its own token.
export async function refusalFaults(engine, port, { timeoutMs = 60000 } = {}) {
  const faults = [];
  for (const r of REFUSALS) {
    const dir = fs.mkdtempSync(path.join(os.tmpdir(), "decorateblocks-refusal-"));
    const file = path.join(dir, `${r.id}.pk3`);
    fs.writeFileSync(file, refusalPk3(r));
    // [Doruk-Aksoy] -stdout puts the script errors, printed before the bridge's console log begins, in the stdio log fuactl keeps.
    const inst = await launchInstance({ engine, port, extraArgs: ["-stdout", "-file", file], cvars: { snd_sfxvolume: 0, snd_musicvolume: 0 } });
    const read = (f) => (fs.existsSync(f) ? fs.readFileSync(f, "utf8") : "");
    const end = Date.now() + timeoutMs;
    while (Date.now() < end && !fatalFromLog(read(inst.stdioLog)) && !(await exited(inst.proc, 500))) { /* [Doruk-Aksoy] The load stops within seconds. */ }
    const stopped = Boolean(fatalFromLog(read(inst.stdioLog)));
    await stopInstance(inst);
    const fault = refusalFault(r, read(inst.stdioLog), stopped);
    if (fault) faults.push(fault);
    try { fs.rmSync(dir, { recursive: true, force: true }); } catch { /* [Doruk-Aksoy] A hidden engine can hold its files a moment after it ends; the temp folder is left. */ }
  }
  return faults;
}

// [Doruk-Aksoy] Script LIVE_SCRIPT's checks run again and finish within a second.
async function respawnChecks(server) {
  await cap.exec(server, `puke ${LIVE_SCRIPT}`);
  await cap.waitTics(server, SETTLE_TICS);
}

export async function judgeLaunch(c, inst, label) {
  await cap.waitTics(c, SETTLE_TICS);
  const faults = judgeWorld(await worldOf(c));
  await respawnChecks(c);
  faults.push(...judgeWorld(await worldOf(c), { runs: 2 }), ...(await playSteps(c)));
  // [Doruk-Aksoy] Two ports up, which no other launch of this run holds while the offline one judges.
  faults.push(...(await refusalFaults(inst.engine, inst.port + 2)));
  return { line: verdict(label, faults, `${CHECKS.length} checks twice, ${STEPS.length} player steps and ${REFUSALS.length} refused blocks pass offline`), failed: faults.length ? 1 : 0 };
}

// [Doruk-Aksoy] Each instance holds every check's result and kids from the join and again once the server has run each check live, and the player's client plays every step.
export async function judgeNetplay(set, label, { config } = {}) {
  const sc = set.server.c;
  await cap.waitTics(sc, SETTLE_TICS);
  const instances = [["server", sc], ...set.clients.map((cl) => [`${cl.role} player ${cl.player}`, cl.c])];
  // [Kaori-Chani] The server's own fields always, a client's snapOnly ones under the snapshot.
  const snap = Number(config?.serverCvars?.fua_snap ?? 0) !== 0;
  const snapOf = (i) => (i === 0) || snap;
  const joined = [];
  for (const [i, [, c]] of instances.entries())
    joined.push(judgeWorld(await worldOf(c), { snap: snapOf(i) }));
  await respawnChecks(sc);
  for (const cl of set.clients) await cap.waitTics(cl.c, 10);
  const lines = [];
  let failed = 0;
  for (const [i, [name, c]] of instances.entries()) {
    const faults = [...joined[i], ...judgeWorld(await worldOf(c), { runs: 2, snap: snapOf(i) })];
    lines.push(verdict(`${label} ${name}`, faults, `${CHECKS.length} checks pass from the join and live, and each kid is held once a run`));
    if (faults.length) failed++;
  }
  const player = set.clients.find((cl) => cl.role === "player");
  const faults = await playSteps(player.c);
  lines.push(verdict(`${label} player ${player.player} steps`, faults, `${STEPS.length} player steps pass on the player's client`));
  if (faults.length) failed++;
  return { lines, failed };
}

// [Doruk-Aksoy] Monsters kept offline, as decorateuzdoom has them.
export const SIDES = [{ name: "vk", launchCvars: { sv_nomonsters: 0 } }];
// [Doruk-Aksoy] The legacy netcode and the snapshot overhaul.
// [Kaori-Chani] Then level 3, where legacy's member commands stop and the props alone carry them.
export const CONFIGS = [
  { name: "legacy", players: 1, observers: 1, serverCvars: LEGACY_SERVER_CVARS },
  { name: "snap", players: 1, observers: 1, serverCvars: SNAP_SERVER_CVARS },
  { name: "snap3", players: 1, observers: 1,
    serverCvars: { ...SNAP_SERVER_CVARS, fua_snap_nolegacy: 3 } }];

// [Doruk-Aksoy] What is wrong with UZDoom's log: each shared check logs its verdict, and each step prints its listing after an echo that names it.
export function judgeUzdoomLog(log) {
  const text = String(log);
  const logged = [...text.matchAll(/zxcheck (\w+) (pass|fail)/g)];
  const times = (id, v) => logged.filter((m) => m[1] === id && m[2] === v).length;
  // [Doruk-Aksoy] Each check runs from the map's start and again from script LIVE_SCRIPT.
  const faults = checksFor(false).flatMap((c) => {
    if (times(c.id, "fail")) return [`${c.id} (${c.what}) failed`];
    return times(c.id, "pass") === 2 ? [] : [`${c.id} (${c.what}) passed ${times(c.id, "pass")} times, not 2`];
  });
  const parts = text.split(/zxstep (\w+)/);
  for (const s of STEPS) {
    const at = parts.indexOf(s.id);
    const fault = at < 0 ? `${s.id} printed nothing` : stepFault(s, parts[at + 1]);
    if (fault) faults.push(fault);
  }
  return faults;
}

export function uzdoomChain() {
  return ["neverswitchonpickup 1", `wait ${SETTLE_TICS}`, `puke ${LIVE_SCRIPT}`, `wait ${SETTLE_TICS}`, ...STEPS.flatMap((s) => [...s.play, `echo zxstep ${s.id}`, "printinv"]), "wait 5", "quit"].join(";");
}

// [Doruk-Aksoy] The shared checks and the steps in UZDoom, judged by its log since no world rpc reaches it.
export function runInUzdoom({ dir = fs.mkdtempSync(path.join(os.tmpdir(), "decorateblocks-uz-")), run = runUzdoom, backend = "gl" } = {}) {
  const file = path.join(dir, "decorateblocks-uz.pk3");
  fs.writeFileSync(file, buildDecorateBlocksPk3({ withFua: false }));
  const faults = judgeUzdoomLog(run({ pk3: file, map: "MAP01", chain: uzdoomChain(), dir: path.join(dir, "run"), backend, timeoutMs: 90000 }));
  // [Doruk-Aksoy] A refused load logs its error and stops on a dialog the launcher closes, so each gets a short wait.
  for (const r of refusalsFor(false)) {
    const refused = path.join(dir, `refusal-${r.id}.pk3`);
    fs.writeFileSync(refused, refusalPk3(r));
    const log = run({ pk3: refused, map: "MAP01", chain: "quit", dir: path.join(dir, `refusal-${r.id}`), backend, timeoutMs: 20000, tries: 1 });
    const fault = refusalFault({ ...r, error: r.uzdoomError || r.error }, log, !uzdoomEntered(log, "MAP01"));
    if (fault) faults.push(`UZDoom: ${fault}`);
  }
  return { line: verdict("uzdoom", faults, `${checksFor(false).length} shared checks, ${STEPS.length} steps and ${refusalsFor(false).length} refused blocks pass in UZDoom`), failed: faults.length ? 1 : 0 };
}

if (process.argv.includes("--uzdoom") && isMain(import.meta.url)) {
  const r = runInUzdoom({ backend: parityUzdoomBackend(process.argv) });
  console.log(r.line);
  process.exit(r.failed ? 1 : 0);
} else {
  runScenarioIfMain(import.meta.url, () => ({ name: "decorateblocks", wad: buildDecorateBlocksPk3(), maps: ["MAP01"], sides: SIDES, configs: CONFIGS,
    judgeLaunch, judgeNetplay }), compareOfflineAndOnline);
}
