// [Doruk-Aksoy] ACS per-actor key/value store (features/acs-handles): exit 0 when values set on an actor read back by key in any case, fall back to a
// default when unset, take handles as values, stop at 64 keys with one warning, die with their actor, and survive a savegame; and when DECORATE's
// fua_ methods (features/decorate-methods) read and write the same keys.
//
// usage:  node scenarios/acsactordata.mjs
import { UdmfMap, wad, mapLumps, pk3 } from "../src/udmf.mjs";
import { acsScripts, callFunc, ACSF, PCD, SCRIPT } from "../src/acs.mjs";
import { SPECIAL, THING } from "../src/doomnums.mjs";
import { runScenarioIfMain, compareEachLaunch, MUTE } from "../src/template.mjs";
import * as cap from "../src/capture.mjs";
import { actorDef } from "../src/decoratechecks.mjs";
import { FN as HANDLES, logged, isRef, slotOf } from "./acshandles.mjs";

const ROOM = { heightfloor: 0, heightceiling: 256, texturefloor: "FLOOR4_8", textureceiling: "CEIL3_5", lightlevel: 192 };
export const FN = { ...HANDLES, SetActorData: 24032, GetActorData: 24033, HasActorData: 24034, ClearActorData: 24035 };
export const KEPT = 5, FULL = 6, SPAWNED = 7, PROBE = 8, CLIENT_PROBE = 9;
export const MAX_KEYS = 64;
const KEYS = Array.from({ length: MAX_KEYS + 1 }, (_, i) => `k${i}`);
// [Doruk-Aksoy] d4, d5 and srv are netacsactordata's own; the rest name the keys DECORATE writes, in other letter case.
export const STRINGS = ["d1", "d2", "d3", " ", "combo", "COMBO", "missing", "friend", "ExplosiveBarrel", ...KEYS, "d4", "d5", "srv",
  "d6", "d7", "AcsKey", "DECOKEY", "decosaw", "DecoKey", "decoclient", "DECOGUN"];
export const S = Object.fromEntries(STRINGS.map((s, i) => [s, i]));

// [Doruk-Aksoy] What the probes' DECORATE and ACS write, and the default a machine without a key reads.
export const DECO_VALUE = 21, ACS_VALUE = 33, CLIENT_VALUE = 4, GUN_VALUE = 5, FALLBACK = -7;

export const fn = (name, ...args) => callFunc(FN[name], args);
export const global = (n) => [PCD.PUSHGLOBALVAR, n];
const keep = (n, words) => [...words, PCD.ASSIGNGLOBALVAR, n];
// [Doruk-Aksoy] The sum of SetActorData's results over the first 64 keys, on the second barrel.
const fillKeys = [PCD.PUSHNUMBER, 0, ...KEYS.slice(0, MAX_KEYS).flatMap((k) => [...fn("SetActorData", global(1), S[k], 1), PCD.ADD])];

export function logScript(tag, values, before = []) {
  return [...before, PCD.BEGINPRINT, PCD.PUSHNUMBER, S[tag], PCD.PRINTSTRING,
    ...values.flatMap((v) => [PCD.PUSHNUMBER, S[" "], PCD.PRINTSTRING, ...v, PCD.PRINTNUMBER]), PCD.ENDLOG, PCD.TERMINATE];
}

export const SCRIPTS = {
  1: logScript("d1", [
    fn("SetActorData", global(0), S.combo, 3), fn("GetActorData", global(0), S.combo), fn("GetActorData", global(0), S.COMBO),
    fn("HasActorData", global(0), S.combo), fn("GetActorData", global(0), S.missing, -9), fn("HasActorData", global(0), S.missing),
    fn("SetActorData", global(0), S.combo, 4), fn("GetActorData", global(0), S.combo),
    fn("SetActorData", global(0), S.friend, global(1)), fn("GetActorData", global(0), S.friend), global(1),
    fn("ClearActorData", global(0), S.friend), fn("HasActorData", global(0), S.friend),
    fillKeys, fn("SetActorData", global(1), S[KEYS[MAX_KEYS]], 1), fn("SetActorData", global(1), S.k0, 9), fn("GetActorData", global(1), S.k0),
    fn("GetActorData", 0, S.combo, 5), fn("SetActorData", 0, S.combo, 1),
  ], [...keep(0, fn("GetActorHandle", KEPT)), ...keep(1, fn("GetActorHandle", FULL))]),
  // [Doruk-Aksoy] The full barrel removed; the next actor asked about takes its slot without its values.
  2: logScript("d2", [fn("GetActorData", global(1), S.k0, -1), global(1), global(2), fn("HasActorData", global(2), S.k0)], [
    PCD.PUSHNUMBER, FULL, PCD.LSPEC1, SPECIAL.Thing_Remove, PCD.DELAYDIRECT, 2,
    ...callFunc(ACSF.SpawnForced, [S.ExplosiveBarrel, 400 * 65536, 300 * 65536, 0, SPAWNED, 0]), PCD.DROP,
    ...keep(2, fn("GetActorHandle", SPAWNED))]),
  // [Doruk-Aksoy] After a savegame round trip, the probe's DECORATE key included.
  3: logScript("d3", [fn("GetActorData", global(0), S.combo), fn("HasActorData", global(0), S.friend), fn("ClearActorData", global(0)), fn("HasActorData", global(0), S.combo),
    fn("GetActorData", fn("GetActorHandle", PROBE), S.DecoKey, FALLBACK)]),
  // [Doruk-Aksoy] ACS sets the key the probe's DECORATE waits for, then reads what its DECORATE set.
  6: logScript("d6", [fn("GetActorData", fn("GetActorHandle", PROBE), S.DECOKEY, FALLBACK), fn("GetActorData", fn("GetActorHandle", PROBE), S.decosaw, FALLBACK)],
    [...fn("SetActorData", fn("GetActorHandle", PROBE), S.AcsKey, ACS_VALUE), PCD.DROP, PCD.DELAYDIRECT, 3]),
  // [Doruk-Aksoy] What DECORATE wrote on the probe, on the client-side-only probe and from the activator's own weapon.
  7: logScript("d7", [fn("GetActorData", fn("GetActorHandle", PROBE), S.DECOKEY, FALLBACK), fn("GetActorData", fn("GetActorHandle", CLIENT_PROBE), S.decoclient, FALLBACK),
    fn("GetActorData", fn("GetActorHandle", 0), S.DECOGUN, FALLBACK)]),
};

// [Doruk-Aksoy] The probes' DECORATE: the probe writes a key, then a second once ACS sets one; the client-side-only probe writes on the machine that spawns it,
// and the armory hands player 1 a gun whose Ready state writes on the player; a spawn state's first frame runs no action, so each probe waits a tic first.
const PROBE_NUM = 32100, CLIENT_PROBE_NUM = 32101, ARMORY_NUM = 32102;
const PROBE_DECORATE = actorDef(`ZxDataProbe ${PROBE_NUM}`, ["+NOGRAVITY", "+NOINTERACTION"], ["TNT1 A 1", `TNT1 A 0 fua_SetActorData(DecoKey, ${DECO_VALUE})`,
  "Watch:", `TNT1 A 1 A_JumpIf(fua_GetActorData(acskey) == ${ACS_VALUE}, "Seen")`, "Loop", "Seen:", "TNT1 A 0 fua_SetActorData(DecoSaw, 1)", "TNT1 A -1", "Stop"])
  + actorDef(`ZxDataClientProbe ${CLIENT_PROBE_NUM}`, ["+CLIENTSIDEONLY", "+NOGRAVITY", "+NOINTERACTION"], ["TNT1 A 1", `TNT1 A 0 fua_SetActorData(DecoClient, ${CLIENT_VALUE})`, "TNT1 A -1", "Stop"])
  + actorDef("ZxDataGun : Weapon", ["Weapon.SelectionOrder 1", "+WEAPON.NOAUTOFIRE"], ["TNT1 A -1", "Stop", "Ready:", `TNT1 A 0 fua_SetActorData(DecoGun, ${GUN_VALUE})`,
    "Idle:", "TNT1 A 1 A_WeaponReady", "Loop", "Select:", "TNT1 A 1 A_Raise", "Loop", "Deselect:", "TNT1 A 1 A_Lower", "Loop", "Fire:", "TNT1 A 1", "Goto Idle"])
  + actorDef("ZxDataGiver : CustomInventory", [], ["TNT1 A -1", "Stop", "Pickup:", 'TNT1 A 0 A_GiveInventory("ZxDataGun")', 'TNT1 A 0 A_SelectWeapon("ZxDataGun")', "Stop"])
  // [Doruk-Aksoy] A netgame's player joins after the map starts and is respawned as it does, so the gun is given again while player 1 lacks it.
  + actorDef(`ZxDataArmory ${ARMORY_NUM}`, ["+NOGRAVITY", "+NOINTERACTION"], ['TNT1 A 5 A_JumpIf(GetPointer(AAPTR_PLAYER1) && !CountInv("ZxDataGun", AAPTR_PLAYER1), "Give")',
    "Loop", "Give:", 'TNT1 A 0 A_GiveInventory("ZxDataGiver", 1, AAPTR_PLAYER1)', "Goto Spawn"]);

// [Doruk-Aksoy] `withScripts` changes the script list and `withMap` the map, as netacsactordata's CLIENTSIDE copies, own steps and player starts do.
export function buildAcsActorDataPk3({ withScripts = (s) => s, withMap = () => {} } = {}) {
  const m = new UdmfMap();
  m.room(0, 0, 512, 512, ROOM, () => ({ side: { texturemiddle: "STARTAN2" } }));
  m.thing({ x: 256, y: 64, angle: 90, type: 1 });
  m.thing({ x: 256, y: 160, angle: 0, type: THING.ExplosiveBarrel, id: KEPT });
  m.thing({ x: 128, y: 300, angle: 0, type: THING.ExplosiveBarrel, id: FULL });
  m.thing({ x: 384, y: 400, angle: 0, type: PROBE_NUM, id: PROBE });
  m.thing({ x: 384, y: 448, angle: 0, type: CLIENT_PROBE_NUM, id: CLIENT_PROBE });
  m.thing({ x: 64, y: 400, angle: 0, type: ARMORY_NUM });
  withMap(m);
  const scripts = withScripts(Object.entries(SCRIPTS).map(([number, code]) => ({ code, type: SCRIPT.CLOSED, number: Number(number) })));
  return pk3([{ name: "maps/MAP01.wad", data: wad(mapLumps("MAP01", m, { behavior: acsScripts(scripts, STRINGS) })) },
    { name: "decorate.txt", data: PROBE_DECORATE }]);
}

export const FULL_WARNING = /fua_SetActorData: a ExplosiveBarrel already carries 64 keys, so "k64" was not set\./g;

// [Doruk-Aksoy] The values a step logged after its tag, or [] with a fault in `faults` when it logged none.
export function stepValues(steps, tag, faults) {
  const v = logged(steps[tag], tag);
  if (!v) faults.push(`script ${tag} logged nothing (${String(steps[tag]).trim().slice(0, 100)})`);
  return v || [];
}

// [Doruk-Aksoy] What is wrong with script 1's log: setting, reading, defaults, a handle as a value, clearing, the 64-key cap and its one warning.
export function judgeFirst(steps) {
  const faults = [];
  const step = (tag) => stepValues(steps, tag, faults);
  const want = (ok, what) => { if (!ok) faults.push(what); };
  const [set, got, gotUpper, has, fallback, hasMissing, reset, regot, setFriend, friend, friendHandle, cleared, hasFriend, filled, past, replace, replaced, zeroGet, zeroSet] = step("d1");
  want(set === 1 && got === 3 && gotUpper === 3 && has === 1, `set and read gave ${set} ${got} ${gotUpper} ${has}, not 1 3 3 1`);
  want(fallback === -9 && hasMissing === 0, `an unset key read ${fallback} and has ${hasMissing}, not -9 and 0`);
  want(reset === 1 && regot === 4, `replacing a value gave ${reset} then ${regot}, not 1 and 4`);
  want(setFriend === 1 && friend === friendHandle && isRef(friendHandle), `a handle stored as a value read ${friend}, not ${friendHandle}`);
  want(cleared === 0 && hasFriend === 0, `clearing one key left has = ${hasFriend}`);
  want(filled === 64 && past === 0, `64 keys set ${filled} times and the 65th gave ${past}, not 64 and 0`);
  want(replace === 1 && replaced === 9, `a full actor's existing key took ${replace} and read ${replaced}, not 1 and 9`);
  want(zeroGet === 5 && zeroSet === 0, `handle 0 read ${zeroGet} and set ${zeroSet}, not the default 5 and 0`);
  const warnings = (String(steps.d1).match(FULL_WARNING) || []).length;
  want(warnings === 1, `the full actor warned ${warnings} times, not once`);
  return faults;
}

// [Doruk-Aksoy] What is wrong with each step's log.
export function judgeActorData(steps) {
  const faults = judgeFirst(steps);
  const step = (tag) => stepValues(steps, tag, faults);
  const want = (ok, what) => { if (!ok) faults.push(what); };
  const [staleGet, removed, spawned, spawnedHas] = step("d2");
  want(staleGet === -1, `a removed actor's handle read ${staleGet}, not the default -1`);
  want(slotOf(spawned) === slotOf(removed) && spawnedHas === 0, `the actor taking the removed one's slot has its values: ${spawnedHas}`);
  const [loaded, loadedFriend, clearAll, afterClear, loadedDeco] = step("d3");
  want(loaded === 4 && loadedFriend === 0, `after a savegame the value read ${loaded} and the cleared key ${loadedFriend}, not 4 and 0`);
  want(clearAll === 0 && afterClear === 0, `clearing every key left combo: ${afterClear}`);
  want(loadedDeco === DECO_VALUE, `after a savegame DECORATE's key read ${loadedDeco}, not ${DECO_VALUE}`);
  const [deco, saw] = step("d6");
  want(deco === DECO_VALUE && saw === 1, `ACS read DECORATE's keys as ${deco} and ${saw}, not ${DECO_VALUE} and 1, the second once DECORATE read ACS's`);
  faults.push(...judgeDecorateWrites(step("d7"), "offline"));
  return faults;
}

// [Doruk-Aksoy] What each side reads of DECORATE's writes: the probe's on the server alone, the client-side-only probe's where it spawns, the gun's where the player's weapon runs.
// [Kaori-Chani] An observer runs the other players' weapons too, so its own store has the gun's.
export const DECORATE_READS = {
  offline: [DECO_VALUE, CLIENT_VALUE, GUN_VALUE], server: [DECO_VALUE, FALLBACK, GUN_VALUE],
  player: [FALLBACK, CLIENT_VALUE, GUN_VALUE], observer: [FALLBACK, CLIENT_VALUE, GUN_VALUE],
};

// [Doruk-Aksoy] What is wrong with script 7's values on `side`.
export function judgeDecorateWrites(values, side) {
  const want = DECORATE_READS[side];
  const names = ["the probe's key", "the client-side-only probe's key", "the gun's key"];
  return want.flatMap((w, i) => (values[i] === w ? [] : [`${side} read ${names[i]} as ${values[i]}, not ${w}`]));
}

export const SIDES = [{ name: "vk", launchCvars: { ...MUTE } }];

export async function judgeLaunch(c, inst, label) {
  const exec = (text) => cap.exec(c, text, { quietMs: 400 });
  await cap.waitTics(c, 10);
  const steps = { d1: await exec("puke 1"), d2: await exec("puke 2"), d6: await exec("puke 6") };
  // [Doruk-Aksoy] Long enough for the armory's gun to be raised.
  await cap.waitTics(c, 40);
  steps.d7 = await exec("puke 7");
  await exec("save fuactl_acsactordata.zds");
  await cap.waitTics(c, 10);
  await exec("load fuactl_acsactordata.zds");
  await cap.waitInLevel(c);
  await cap.waitTics(c, 5);
  steps.d3 = await exec("puke 3");
  const faults = judgeActorData(steps);
  return { line: faults.length ? `FAIL ${label}: ${faults.join("; ")}` : `PASS ${label}: values read back by key, take handles, stop at 64 keys with one warning, die with their actor and survive a savegame, DECORATE's keys among them`, failed: faults.length ? 1 : 0 };
}

runScenarioIfMain(import.meta.url, () => ({ name: "acsactordata", wad: buildAcsActorDataPk3(), maps: ["MAP01"], sides: SIDES, judgeLaunch }), compareEachLaunch);
