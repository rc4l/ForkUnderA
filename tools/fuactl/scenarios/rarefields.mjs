// [Doruk-Aksoy] An actor's rare fields (features/actor-layout's block) and the fields its class holds (FActorInfo::Fields): a script's change to one statue stays that statue's, its siblings, a child class, a skip_super class and a later spawn read their class values, through ACS properties, DECORATE expressions and fua_GetField, and all of it survives a savegame.
//
// usage:  node scenarios/rarefields.mjs [port]
import { UdmfMap, wad, mapLumps, pk3 } from "../src/udmf.mjs";
import { acsScripts, callFunc, checksScript, failedChecks, ACSF, PCD } from "../src/acs.mjs";
import { runScenarioIfMain, compareEachLaunch, MUTE } from "../src/template.mjs";
import * as cap from "../src/capture.mjs";
import { FN as HANDLES } from "./acshandles.mjs";

const ROOM = { heightfloor: 0, heightceiling: 160, texturefloor: "FLOOR4_8", textureceiling: "CEIL3_5", lightlevel: 192 };
export const COUNTER_CVAR = "zx_rarefields_wrong";
export const PARENT = "ZXRareParent", CHILD = "ZXRareChild", HEIR = "ZXRareHeir";
export const ED = { [PARENT]: 15096, [CHILD]: 15097, [HEIR]: 15098 };
// [Doruk-Aksoy] The statue the script changes, its sibling, the child that sets its own accuracy, the heir that sets nothing, and the one spawned after the change.
export const TID = { changed: 31, sibling: 32, child: 33, heir: 34, spawned: 35, skip: 36 };
// [Doruk-Aksoy] GetActorProperty's numbers (p_acs.cpp APROP_), GetUserVariable, and acs-fields' GetField.
export const APROP = { score: 22, accuracy: 33, stamina: 34, damageFactor: 24, damageMultiplier: 43, seeSound: 5, activeSound: 9, mass: 32, bounceFactor: 63, wallBounceFactor: 64 };
const FN = { GetUserVariable: 25, GetField: 24030, GetActorHandle: HANDLES.GetActorHandle };
export const CLASS = { accuracy: 11, stamina: 22, ripperLevel: 3, childAccuracy: 44, bounce: 0.5, childBounce: 0.125, wallBounce: 0.25, push: 0.5, kickback: 7,
  painThreshold: 5, defThreshold: 9, damageFactor: 0.5, damageMultiply: 2, childDamageFactor: 0.25 };
// [Doruk-Aksoy] Actor's own damage values (actor.txt), which skip_super hands back.
export const ACTOR_DAMAGE = { painThreshold: 0, defThreshold: 100, damageFactor: 1, damageMultiply: 1 };
// [Doruk-Aksoy] Actor's own WallBounceFactor (actor.txt), which skip_super hands back.
export const ACTOR_WALL_BOUNCE = 0.75;
export const CHANGED = { score: 77, accuracy: 78, stamina: 79, damageFactor: 0.75, damageMultiply: 3, mass: 999, seeSound: "zxrare/changed", bounce: 0.875, wallBounce: 0.625 };
// [Doruk-Aksoy] The fields moved into the block from the actor, read beside Mass, which stays on it, the child setting its own Mass and SeeSound.
export const MOVED = { mass: 321, childMass: 654, meleeThreshold: 48, maxTargetRange: 900, seeSound: "zxrare/see", childSeeSound: "zxrare/childsee", activeSound: "zxrare/active" };
// [Doruk-Aksoy] Actor's own Mass (actor.txt), which skip_super hands back.
export const ACTOR_MASS = 100;
export const SNDINFO = [[MOVED.seeSound, "DSPOSIT1"], [MOVED.childSeeSound, "DSPOSIT2"], [MOVED.activeSound, "DSPOSACT"], [CHANGED.seeSound, "DSPOSIT3"]].map(([n, l]) => `${n} ${l}`).join("\n") + "\n";
// [Doruk-Aksoy] String 0 is the counter checksScript adds to.
export const STRINGS = [COUNTER_CVAR, "user_sum", "accuracy", "RipperLevel", PARENT, "user_bounce", "bouncefactor", "wallbouncefactor", "user_class", "user_damage", "painthreshold", "defthreshold",
  "user_moved", "mass", "meleethreshold", "lastbump", CHANGED.seeSound, MOVED.seeSound, MOVED.childSeeSound, MOVED.activeSound];
export const S = Object.fromEntries(STRINGS.map((s, i) => [s, i]));
const FIXED = (v) => v * 65536;

// [Doruk-Aksoy] Statues that are not monsters, so offline's sv_nomonsters keeps them, each tic summing accuracy and stamina through a DECORATE expression.
export const DECORATE = `actor ${PARENT} ${ED[PARENT]}\n{\n  +SOLID\n  Radius 16\n  Height 56\n  Accuracy ${CLASS.accuracy}\n  Stamina ${CLASS.stamina}\n  RipperLevel ${CLASS.ripperLevel}\n  BounceFactor ${CLASS.bounce}\n  WallBounceFactor ${CLASS.wallBounce}\n  PushFactor ${CLASS.push}\n  ProjectileKickback ${CLASS.kickback}\n  PainType "ZxRarePain"\n  PainThreshold ${CLASS.painThreshold}\n  DefThreshold ${CLASS.defThreshold}\n  DamageFactor ${CLASS.damageFactor}\n  DamageMultiply ${CLASS.damageMultiply}\n  Mass ${MOVED.mass}\n  MeleeThreshold ${MOVED.meleeThreshold}\n  MaxTargetRange ${MOVED.maxTargetRange}\n  SeeSound "${MOVED.seeSound}"\n  ActiveSound "${MOVED.activeSound}"\n  var int user_sum;\n  var int user_bounce;\n  var int user_class;\n  var int user_damage;\n  var int user_moved;\n  states\n  {\n  Spawn:\n    POSS A 0 A_SetUserVar("user_bounce", bouncefactor * 1000 + wallbouncefactor * 100)\n    POSS A 0 A_SetUserVar("user_class", pushfactor * 1000 + projectilekickback + (PainType == "ZxRarePain") * 10000)\n    POSS A 0 A_SetUserVar("user_damage", damagefactor * 1000 + damagemultiply * 100 + painthreshold * 10 + defthreshold)\n    POSS A 0 A_SetUserVar("user_moved", mass + meleethreshold + maxtargetrange + lastpush + lastbump)\n    POSS A 1 A_SetUserVar("user_sum", accuracy + stamina)\n    loop\n  }\n}\n`
  + `actor ${CHILD} : ${PARENT} ${ED[CHILD]}\n{\n  Accuracy ${CLASS.childAccuracy}\n  BounceFactor ${CLASS.childBounce}\n  PainType "ZxChildPain"\n  DamageFactor ${CLASS.childDamageFactor}\n  Mass ${MOVED.childMass}\n  SeeSound "${MOVED.childSeeSound}"\n}\n`
  + `actor ${HEIR} : ${PARENT} ${ED[HEIR]}\n{\n}\n`;

export const SPAWN_AT = { x: 640, y: 384 };

// [Doruk-Aksoy] Parent classes whose user variables grow (and may move) their defaults before a child of each is made, parent k holding k % 16 + 1 variables, enough pairs that a child lands where a moved parent was.
export const GROWN = { count: 64, firstEd: 15100, firstTid: 101 };
export const grownName = (k, child = false) => `ZXRareGrown${k}${child ? "Child" : ""}`;
export const GROWN_DECORATE = Array.from({ length: GROWN.count }, (_, i) => {
  const k = i + 1;
  const vars = Array.from({ length: i % 16 + 1 }, (_, v) => `  var int user_v${v};
`).join("");
  return `actor ${grownName(k)} ${GROWN.firstEd + i}
{
  +SOLID
  Accuracy ${CLASS.accuracy}
${vars}  states
  {
  Spawn:
    POSS A -1
    stop
  }
}
`
    + `actor ${grownName(k, true)} : ${grownName(k)}
{
  Accuracy ${CLASS.childAccuracy}
}
`;
}).join("");
// [Doruk-Aksoy] A class whose skip_super copies AActor's defaults over its own and writes no rare field, which must still own its block or hold none.
export const SKIP = "ZXRareSkip";
export const SKIP_ED = 15099;
export const SKIP_DECORATE = `actor ${SKIP} ${SKIP_ED}\n{\n  skip_super\n  +SOLID\n  states\n  {\n  Spawn:\n    POSS A -1\n    stop\n  }\n}\n`;

// [Doruk-Aksoy] fua_dev_classblocks' counts, or null when it printed none.
export function classBlocks(text) {
  const m = /fua_dev_classblocks: owned (\d+) shared (\d+) none (\d+)/.exec(String(text));
  const names = [...String(text).matchAll(/^\s+(\S+) reads a block it does not own/gm)].map((n) => n[1]);
  return m ? { owned: Number(m[1]), shared: Number(m[2]), none: Number(m[3]), names } : null;
}

// [Doruk-Aksoy] What is wrong with the class blocks: any class reading a block it does not own, which shutdown reads after its owner frees it.
export function judgeClassBlocks(counts) {
  if (counts === null) return ["fua_dev_classblocks printed nothing"];
  return counts.shared > 0 ? [`${counts.shared} class(es) read a rare-field block they do not own${counts.names && counts.names.length ? `: ${counts.names.join(", ")}` : ""}`] : [];
}

export const GROWN_TIDS = Array.from({ length: GROWN.count }, (_, i) => GROWN.firstTid + i);

export function buildRareFieldsMap() {
  const m = new UdmfMap();
  m.room(0, 0, 768, 512, ROOM, () => ({ side: { texturemiddle: "STARTAN2" } }));
  m.thing({ x: 384, y: 64, angle: 90, type: 1 });
  m.thing({ x: 128, y: 384, angle: 270, type: ED[PARENT], id: TID.changed });
  m.thing({ x: 256, y: 384, angle: 270, type: ED[PARENT], id: TID.sibling });
  m.thing({ x: 384, y: 384, angle: 270, type: ED[CHILD], id: TID.child });
  m.thing({ x: 512, y: 384, angle: 270, type: ED[HEIR], id: TID.heir });
  m.thing({ x: 704, y: 448, angle: 270, type: SKIP_ED, id: TID.skip });
  GROWN_TIDS.forEach((tid, i) => m.thing({ x: 32 + (i % 16) * 44, y: 140 + Math.floor(i / 16) * 44, angle: 270, type: GROWN.firstEd + i, id: tid }));
  return m;
}

// [Doruk-Aksoy] The words that leave a statue's value on the stack: a property, its user_sum, a field by name, or how many things hold a tid.
export const READ = {
  prop: ([tid, prop]) => [PCD.PUSHNUMBER, tid, PCD.PUSHNUMBER, prop, PCD.GETACTORPROPERTY],
  user: (tid) => callFunc(FN.GetUserVariable, [tid, S.user_sum]),
  bounce: (tid) => callFunc(FN.GetUserVariable, [tid, S.user_bounce]),
  classSum: (tid) => callFunc(FN.GetUserVariable, [tid, S.user_class]),
  damageSum: (tid) => callFunc(FN.GetUserVariable, [tid, S.user_damage]),
  movedSum: (tid) => callFunc(FN.GetUserVariable, [tid, S.user_moved]),
  sound: ([tid, prop, name]) => callFunc(ACSF.CheckActorProperty, [tid, prop, S[name]]),
  check: ([tid, prop, value]) => callFunc(ACSF.CheckActorProperty, [tid, prop, value]),
  field: ([tid, name]) => callFunc(FN.GetField, [callFunc(FN.GetActorHandle, [tid]), name]),
  count: (tid) => [PCD.PUSHNUMBER, 0, PCD.PUSHNUMBER, tid, PCD.THINGCOUNT],
  accuracySum: (tids) => [PCD.PUSHNUMBER, 0, ...tids.flatMap((tid) => [PCD.PUSHNUMBER, tid, PCD.PUSHNUMBER, APROP.accuracy, PCD.GETACTORPROPERTY, PCD.ADD])],
};

const classChecks = (name, tid, accuracy) => [
  [`the ${name}'s score`, "prop", [tid, APROP.score], 0],
  [`the ${name}'s accuracy`, "prop", [tid, APROP.accuracy], accuracy],
  [`the ${name}'s stamina`, "prop", [tid, APROP.stamina], CLASS.stamina],
  [`the ${name}'s DECORATE sum`, "user", tid, accuracy + CLASS.stamina],
  [`the ${name}'s RipperLevel field`, "field", [tid, S.RipperLevel], CLASS.ripperLevel],
];
// [Doruk-Aksoy] What user_bounce holds for a class's bounce factors, read through a DECORATE expression.
export const bounceSum = (bounce, wall = CLASS.wallBounce) => Math.trunc(bounce * 1000 + wall * 100);
// [Doruk-Aksoy] What user_class holds: pushfactor, ProjectileKickback and whether PainType is the parent's, read through DECORATE expressions.
export const classSum = (ownPain) => CLASS.push * 1000 + CLASS.kickback + (ownPain ? 10000 : 0);
const fieldChecks = (name, tid, bounce = CLASS.bounce, ownPain = true, wall = CLASS.wallBounce) => [
  [`the ${name}'s DECORATE bounce factors`, "bounce", tid, bounceSum(bounce, wall)],
  [`the ${name}'s DECORATE pushfactor, kickback and pain type`, "classSum", tid, classSum(ownPain)],
  [`the ${name}'s bouncefactor field`, "field", [tid, S.bouncefactor], FIXED(bounce)],
  [`the ${name}'s wallbouncefactor field`, "field", [tid, S.wallbouncefactor], FIXED(wall)],
];
// [Doruk-Aksoy] The fields each class holds for all its actors (FActorInfo::Fields) and the bounce factors, which script 1 changes on one statue, a run of their own since a counter holds 30 checks.
export const CLASS_CHECKS = [
  ...fieldChecks("changed statue", TID.changed, CHANGED.bounce, true, CHANGED.wallBounce),
  ...fieldChecks("sibling", TID.sibling),
  ...fieldChecks("child", TID.child, CLASS.childBounce, false),
  ...fieldChecks("heir", TID.heir),
  ...fieldChecks("spawned statue", TID.spawned),
  ["the changed statue's APROP_FUA_BounceFactor", "prop", [TID.changed, APROP.bounceFactor], FIXED(CHANGED.bounce)],
  ["the changed statue's APROP_FUA_WallBounceFactor, checked", "check", [TID.changed, APROP.wallBounceFactor, FIXED(CHANGED.wallBounce)], 1],
  ["the sibling's APROP_FUA_BounceFactor, its class's", "prop", [TID.sibling, APROP.bounceFactor], FIXED(CLASS.bounce)],
  ["the skip_super class's wallbouncefactor field, Actor's own", "field", [TID.skip, S.wallbouncefactor], FIXED(ACTOR_WALL_BOUNCE)],
];
// [Doruk-Aksoy] What user_damage holds for an actor's damage factor and multiplier and its class's pain and chase thresholds, read through a DECORATE expression.
export const damageSum = (factor, multiply = CLASS.damageMultiply) => Math.trunc(factor * 1000 + multiply * 100 + CLASS.painThreshold * 10 + CLASS.defThreshold);
const damageChecks = (name, tid, factor = CLASS.damageFactor, multiply = CLASS.damageMultiply) => [
  [`the ${name}'s DamageFactor`, "prop", [tid, APROP.damageFactor], FIXED(factor)],
  [`the ${name}'s DamageMultiplier`, "prop", [tid, APROP.damageMultiplier], FIXED(multiply)],
  [`the ${name}'s DECORATE damage values`, "damageSum", tid, damageSum(factor, multiply)],
];
// [Doruk-Aksoy] The damage values the rare-field block holds, a run of their own, the changed statue's set by script 1 and the rest at their class's.
export const DAMAGE_CHECKS = [
  ...damageChecks("changed statue", TID.changed, CHANGED.damageFactor, CHANGED.damageMultiply),
  ["the changed statue's PainThreshold field", "field", [TID.changed, S.painthreshold], CLASS.painThreshold],
  ...damageChecks("sibling", TID.sibling),
  ["the sibling's DefThreshold field", "field", [TID.sibling, S.defthreshold], CLASS.defThreshold],
  ...damageChecks("child", TID.child, CLASS.childDamageFactor),
  ...damageChecks("heir", TID.heir),
  ...damageChecks("spawned statue", TID.spawned),
  ["the skip_super class's DamageFactor, Actor's own", "prop", [TID.skip, APROP.damageFactor], FIXED(ACTOR_DAMAGE.damageFactor)],
  ["the skip_super class's DamageMultiplier, Actor's own", "prop", [TID.skip, APROP.damageMultiplier], FIXED(ACTOR_DAMAGE.damageMultiply)],
  ["the skip_super class's DefThreshold field, Actor's own", "field", [TID.skip, S.defthreshold], ACTOR_DAMAGE.defThreshold],
  ["the skip_super class's PainThreshold field, Actor's own", "field", [TID.skip, S.painthreshold], ACTOR_DAMAGE.painThreshold],
];
// [Doruk-Aksoy] What user_moved holds: Mass, the two thresholds and the push and bump times, read through a DECORATE expression.
export const movedSum = (mass) => mass + MOVED.meleeThreshold + MOVED.maxTargetRange;
const movedChecks = (name, tid, mass, seeSound) => [
  [`the ${name}'s Mass`, "prop", [tid, APROP.mass], mass],
  [`the ${name}'s DECORATE Mass and thresholds`, "movedSum", tid, movedSum(mass)],
  [`the ${name}'s SeeSound`, "sound", [tid, APROP.seeSound, seeSound], 1],
];
// [Doruk-Aksoy] The fields moved into the block from the actor, a run of their own, the changed statue's Mass and SeeSound set by script 1.
export const MOVED_CHECKS = [
  ...movedChecks("changed statue", TID.changed, CHANGED.mass, CHANGED.seeSound),
  ["the changed statue's mass field", "field", [TID.changed, S.mass], CHANGED.mass],
  ...movedChecks("sibling", TID.sibling, MOVED.mass, MOVED.seeSound),
  ["the sibling's meleethreshold field", "field", [TID.sibling, S.meleethreshold], FIXED(MOVED.meleeThreshold)],
  ["the sibling's lastbump field", "field", [TID.sibling, S.lastbump], 0],
  ...movedChecks("child", TID.child, MOVED.childMass, MOVED.childSeeSound),
  ["the child's ActiveSound, its parent's", "sound", [TID.child, APROP.activeSound, MOVED.activeSound], 1],
  ...movedChecks("heir", TID.heir, MOVED.mass, MOVED.seeSound),
  ...movedChecks("spawned statue", TID.spawned, MOVED.mass, MOVED.seeSound),
  ["the skip_super class's Mass, Actor's own", "prop", [TID.skip, APROP.mass], ACTOR_MASS],
];
export const CHECKS = [
  ["the changed statue's score", "prop", [TID.changed, APROP.score], CHANGED.score],
  ["the changed statue's accuracy", "prop", [TID.changed, APROP.accuracy], CHANGED.accuracy],
  ["the changed statue's stamina", "prop", [TID.changed, APROP.stamina], CHANGED.stamina],
  ["the changed statue's DECORATE sum", "user", TID.changed, CHANGED.accuracy + CHANGED.stamina],
  ["the changed statue's accuracy field", "field", [TID.changed, S.accuracy], CHANGED.accuracy],
  ...classChecks("sibling", TID.sibling, CLASS.accuracy),
  ...classChecks("child", TID.child, CLASS.childAccuracy),
  ...classChecks("heir", TID.heir, CLASS.accuracy),
  ["one actor was spawned", "count", TID.spawned, 1],
  ...classChecks("spawned statue", TID.spawned, CLASS.accuracy).slice(0, 4),
  ["every grown parent's accuracy beside its child's", "accuracySum", GROWN_TIDS, GROWN.count * CLASS.accuracy],
];

// [Doruk-Aksoy] Script 1: one statue's score, accuracy, stamina, damage factor and multiplier, Mass, SeeSound and bounce factors change, then another of its class is spawned.
function changeStatue() {
  const set = (prop, value) => [PCD.PUSHNUMBER, TID.changed, PCD.PUSHNUMBER, prop, PCD.PUSHNUMBER, value, PCD.SETACTORPROPERTY];
  return [...set(APROP.score, CHANGED.score), ...set(APROP.accuracy, CHANGED.accuracy), ...set(APROP.stamina, CHANGED.stamina),
    ...set(APROP.damageFactor, FIXED(CHANGED.damageFactor)), ...set(APROP.damageMultiplier, FIXED(CHANGED.damageMultiply)),
    ...set(APROP.mass, CHANGED.mass), ...set(APROP.seeSound, S[CHANGED.seeSound]),
    ...set(APROP.bounceFactor, FIXED(CHANGED.bounce)), ...set(APROP.wallBounceFactor, FIXED(CHANGED.wallBounce)),
    ...callFunc(ACSF.SpawnForced, [S[PARENT], FIXED(SPAWN_AT.x), FIXED(SPAWN_AT.y), 0, TID.spawned, 0]), PCD.DROP, PCD.TERMINATE];
}

// [Doruk-Aksoy] Script 2 comes first and scripts 3 to 5 get their starts: checksScript resolves its jumps from the lump's first word.
export function rareFieldsBehavior() {
  return acsScripts([
    { code: checksScript(CHECKS, READ), open: false, number: 2 },
    { code: (at) => checksScript(CLASS_CHECKS, READ, { at }), open: false, number: 3 },
    { code: (at) => checksScript(DAMAGE_CHECKS, READ, { at }), open: false, number: 4 },
    { code: (at) => checksScript(MOVED_CHECKS, READ, { at }), open: false, number: 5 },
    { code: changeStatue(), open: false, number: 1 },
  ], STRINGS);
}

export function buildRareFieldsPk3() {
  return pk3([
    { name: "maps/MAP01.wad", data: wad(mapLumps("MAP01", buildRareFieldsMap(), { behavior: rareFieldsBehavior() })) },
    { name: "decorate.txt", data: DECORATE + GROWN_DECORATE + SKIP_DECORATE },
    { name: "cvarinfo.txt", data: `server int ${COUNTER_CVAR} = 0;\n` },
    { name: "sndinfo.txt", data: SNDINFO },
  ]);
}

const cvarValue = (text, name) => {
  const m = new RegExp(`"${name}" is "(-?\\d+)"`).exec(String(text));
  return m ? Number(m[1]) : null;
};

// [Doruk-Aksoy] The failures one check run's counter shows, each named with when it ran.
export function judgeCounter(when, value, checks = CHECKS) {
  if (value === null || value < 1) return [`the ${when} checks never ran`];
  return failedChecks(checks, value).map((what) => `${when}: ${what}`);
}

export async function judgeLaunch(c, inst, label) {
  const exec = (text) => cap.exec(c, text, { quietMs: 400 });
  const counter = async () => cvarValue(await exec(COUNTER_CVAR), COUNTER_CVAR);
  await cap.waitTics(c, 10);
  await exec("puke 1");
  // [Doruk-Aksoy] Each run of checks from a zeroed counter: the rare fields' (script 2), the class-held ones' (script 3), the damage values' (script 4), then the moved ones' (script 5).
  const runChecks = async (when) => {
    const out = [];
    for (const [script, checks, what] of [[2, CHECKS, when], [3, CLASS_CHECKS, `${when} (class fields)`], [4, DAMAGE_CHECKS, `${when} (damage values)`], [5, MOVED_CHECKS, `${when} (moved fields)`]]) {
      await exec(`${COUNTER_CVAR} 0`);
      await exec(`puke ${script}`);
      await cap.waitTics(c, 5);
      out.push(...judgeCounter(what, await counter(), checks));
    }
    return out;
  };
  await cap.waitTics(c, 10);
  const faults = await runChecks("before the save");
  faults.push(...judgeClassBlocks(classBlocks(await exec("fua_dev_classblocks list"))));
  await exec("save fuactl_rarefields.zds");
  await cap.waitTics(c, 10);
  await exec("load fuactl_rarefields.zds");
  await cap.waitInLevel(c);
  await cap.waitTics(c, 5);
  faults.push(...await runChecks("after the load"));
  return faults.length ? { line: `FAIL ${label}: ${faults.join("; ")}`, failed: 1 }
    : { line: `PASS ${label}: the changed statue kept its values alone, its class read its own, before and after a savegame`, failed: 0 };
}

export const SIDES = [{ name: "vk", launchCvars: { ...MUTE } }];

runScenarioIfMain(import.meta.url, () => ({ name: "rarefields", wad: buildRareFieldsPk3(), maps: ["MAP01"], sides: SIDES, judgeLaunch }), compareEachLaunch);
