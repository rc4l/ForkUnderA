// [Doruk-Aksoy] Actor references (features/actor-refs), single player: exit 0 when a handle, negative, names its actor in TID arguments (ThingCount,
// GetActorProperty, CheckActorClass, SpawnSpotForced's spot, Thing_ChangeTID's old TID, Thing_Hate's hatee), ActivatorRef's p-code and
// fua_ActivatorRef give the activator's, negative TIDs above FUA_REF_MAX work as TIDs, one at or below it is never given and warns once a map a kind,
// and a removed actor's reference names nothing.
//
// usage:  node scenarios/actorrefs.mjs
import { UdmfMap, wad, mapLumps, pk3 } from "../src/udmf.mjs";
import { acsScripts, callFunc, ACSF, PCD, SCRIPT } from "../src/acs.mjs";
import { SPECIAL, THING } from "../src/doomnums.mjs";
import { runScenarioIfMain, compareEachLaunch, MUTE } from "../src/template.mjs";
import * as cap from "../src/capture.mjs";
import { stepValues, isRef, REF_MAX } from "./acshandles.mjs";

const ROOM = { heightfloor: 0, heightceiling: 256, texturefloor: "FLOOR4_8", textureceiling: "CEIL3_5", lightlevel: 192 };
export const FN = { GetActorHandle: 24020, ActivatorRef: 24145 };
// [Doruk-Aksoy] Thing_Hate's type 5 hates the hatee alone, players never.
const THING_HATE = 177, HATE_IGNORING_PLAYERS = 5, AAPTR_TARGET = 2, APROP_HEALTH = 0;
// [Doruk-Aksoy] The negative TIDs are ordinary ones, as ZDoom Wars gives its damage numbers.
export const TID = { barrel: 5, renamed: 6, spawned: 9, hater: 20, hatee: 21, mapNegative: -4, spawnNegative: -3, changed: -9 };
// [Doruk-Aksoy] TIDs in the reference range, each refused.
export const REFUSED = { map: REF_MAX - 4, spawn: REF_MAX - 3, change: [REF_MAX - 7, REF_MAX - 8], method: [REF_MAX - 9, REF_MAX - 10] };
// [Doruk-Aksoy] A map thing whose spawn asks the ChangeTid method for two TIDs in the reference range, refused with one warning, then a negative one it keeps.
export const CHANGER = { name: "RefTidChanger", doomednum: 25145 };
export const DECORATE = `Actor ${CHANGER.name} ${CHANGER.doomednum}\n{\n  +NOINTERACTION\n  States\n  {\n  Spawn:\n    TNT1 A 0 NoDelay { ChangeTid(${REFUSED.method[0]}); ChangeTid(${REFUSED.method[1]}); ChangeTid(${TID.changed}); }\n    TNT1 A -1\n    Stop\n  }\n}\n`;
export const STRINGS = ["r1", "r2", "r3", "r4", " ", "ExplosiveBarrel"];
const S = Object.fromEntries(STRINGS.map((s, i) => [s, i]));
// [Doruk-Aksoy] The refusals each warn once a map, whatever the number of refusals.
export const WARNING = (kind) => new RegExp(`\\b${kind}: a TID at or below ${REF_MAX} is an actor reference in FUA, so it was not given`, "g");

const global = (n) => [PCD.PUSHGLOBALVAR, n];
const keep = (n, words) => [...words, PCD.ASSIGNGLOBALVAR, n];
const handle = (tid, aaptr) => callFunc(FN.GetActorHandle, aaptr === undefined ? [tid] : [tid, aaptr]);
const push = (v) => (Array.isArray(v) ? v : [PCD.PUSHNUMBER, v]);
const count = (tid) => [PCD.PUSHNUMBER, 0, ...push(tid), PCD.THINGCOUNT];
const countBarrels = [PCD.PUSHNUMBER, S.ExplosiveBarrel, PCD.PUSHNUMBER, 0, PCD.THINGCOUNTNAME];
const health = (tid) => [...push(tid), PCD.PUSHNUMBER, APROP_HEALTH, PCD.GETACTORPROPERTY];
const isBarrel = (tid) => callFunc(ACSF.CheckActorClass, [push(tid), S.ExplosiveBarrel]);
const special = (n, ...args) => [...args.flatMap(push), PCD.LSPEC1 + args.length - 1, n];
const spawnAt = (spot, newtid) => callFunc(ACSF.SpawnSpotForced, [S.ExplosiveBarrel, push(spot), newtid, 0]);

function logScript(tag, values, before = []) {
  return [...before, PCD.BEGINPRINT, PCD.PUSHNUMBER, S[tag], PCD.PRINTSTRING,
    ...values.flatMap((v) => [PCD.PUSHNUMBER, S[" "], PCD.PRINTSTRING, ...v, PCD.PRINTNUMBER]), PCD.ENDLOG, PCD.TERMINATE];
}

// [Doruk-Aksoy] Global 0 holds the barrel's reference, global 1 the hatee's.
export const SCRIPTS = {
  // [Doruk-Aksoy] A reference in TID arguments, the activator's three ways, and the negative TIDs the map thing and ChangeTid kept.
  1: logScript("r1", [global(0), count(global(0)), health(global(0)), isBarrel(global(0)), [PCD.FUA_ACTIVATORREF], callFunc(FN.ActivatorRef, []), handle(0), count(TID.barrel),
    count(TID.mapNegative), health(TID.mapNegative), count(TID.changed)],
    keep(0, handle(TID.barrel))),
  // [Doruk-Aksoy] Two refused changes warning once, a rename, and spawns with a TID, a refused one and a negative one.
  2: logScript("r2", [count(TID.barrel), count(global(0)), count(TID.renamed), spawnAt(global(0), TID.spawned), count(TID.spawned), spawnAt(global(0), REFUSED.spawn),
    spawnAt(global(0), TID.spawnNegative), count(TID.spawnNegative), countBarrels], [
    ...special(SPECIAL.Thing_ChangeTID, global(0), REFUSED.change[0]), ...special(SPECIAL.Thing_ChangeTID, global(0), REFUSED.change[1]), PCD.DELAYDIRECT, 1,
    ...special(SPECIAL.Thing_ChangeTID, global(0), TID.renamed)]),
  // [Doruk-Aksoy] After Thing_Remove, the reference names nothing while TIDs still work.
  3: logScript("r3", [count(global(0)), health(global(0)), isBarrel(global(0)), count(TID.spawned)],
    [...special(SPECIAL.Thing_Remove, global(0)), PCD.DELAYDIRECT, 2]),
  // [Doruk-Aksoy] Thing_Hate with a reference as the hatee: the hater's look finds that one actor.
  4: logScript("r4", [handle(TID.hater, AAPTR_TARGET), global(1)],
    [...keep(1, handle(TID.hatee)), ...special(THING_HATE, TID.hater, global(1), HATE_IGNORING_PLAYERS), PCD.DELAYDIRECT, 35]),
};

export function buildActorRefsPk3() {
  const scripts = Object.entries(SCRIPTS).map(([number, code]) => ({ code, type: SCRIPT.CLOSED, number: Number(number) }));
  const m = new UdmfMap();
  m.room(0, 0, 1024, 512, ROOM, () => ({ side: { texturemiddle: "STARTAN2" } }));
  m.thing({ x: 128, y: 64, angle: 90, type: 1 });
  m.thing({ x: 256, y: 160, angle: 0, type: THING.ExplosiveBarrel, id: TID.barrel });
  m.thing({ x: 128, y: 400, angle: 0, type: THING.ExplosiveBarrel, id: TID.mapNegative });
  m.thing({ x: 256, y: 400, angle: 0, type: THING.ExplosiveBarrel, id: REFUSED.map });
  // [Doruk-Aksoy] The hater faces the hatee, which faces away from everyone.
  m.thing({ x: 600, y: 256, angle: 0, type: THING.DoomImp, id: TID.hater });
  m.thing({ x: 850, y: 256, angle: 0, type: THING.DoomImp, id: TID.hatee });
  m.thing({ x: 128, y: 300, angle: 0, type: CHANGER.doomednum });
  return pk3([
    { name: "DECORATE.txt", data: Buffer.from(DECORATE) },
    { name: "maps/MAP01.wad", data: wad(mapLumps("MAP01", m, { behavior: acsScripts(scripts, STRINGS) })) },
  ]);
}

// [Doruk-Aksoy] What is wrong with each step's log and the console's warnings.
export function judgeRefs(steps) {
  const faults = [];
  const want = (ok, what) => { if (!ok) faults.push(what); };
  const [ref, refCount, refHealth, refBarrel, pcode, call, own, byTid, negCount, negHealth, changed] = stepValues(steps, "r1", faults);
  want(isRef(ref), `fua_GetActorHandle gave ${ref}, not a reference`);
  want(refCount === 1 && refHealth === 20 && refBarrel === 1, `the reference in ThingCount, GetActorProperty and CheckActorClass read ${refCount} ${refHealth} ${refBarrel}, not 1 20 1`);
  want(isRef(pcode) && pcode === call && call === own, `ActivatorRef's p-code gave ${pcode}, fua_ActivatorRef ${call} and fua_GetActorHandle(0) ${own}, not one reference`);
  want(byTid === 1, `the barrel's TID counted ${byTid}, not 1`);
  want(negCount === 1 && negHealth === 20 && changed === 1, `TID ${TID.mapNegative} counted ${negCount} with health ${negHealth} and ChangeTid's TID ${TID.changed} counted ${changed}, not 1 20 1`);
  const [oldTid, stillRef, renamed, spawnedOk, spawned, refusedOk, negativeOk, negative, barrels] = stepValues(steps, "r2", faults);
  want(oldTid === 0 && stillRef === 1, `after Thing_ChangeTID to a TID in the reference range its old TID counted ${oldTid} and its reference ${stillRef}, not 0 and 1`);
  want(renamed === 1, `Thing_ChangeTID by reference to TID ${TID.renamed} counted ${renamed}, not 1`);
  want(spawnedOk === 1 && spawned === 1, `SpawnSpotForced at the reference gave ${spawnedOk} and TID ${TID.spawned} counted ${spawned}, not 1 and 1`);
  want(refusedOk === 1 && negativeOk === 1 && negative === 1 && barrels === 6, `SpawnSpotForced with a refused TID gave ${refusedOk}, with TID ${TID.spawnNegative} ${negativeOk} counting ${negative}, and the barrels numbered ${barrels}, not 1, 1 counting 1, and 6`);
  const [goneCount, goneHealth, goneBarrel, keptTid] = stepValues(steps, "r3", faults);
  want(goneCount === 0 && goneHealth === 0 && goneBarrel === 0 && keptTid === 1, `after Thing_Remove the reference read ${goneCount} ${goneHealth} ${goneBarrel} and TID ${TID.spawned} ${keptTid}, not 0 0 0 and 1`);
  const [target, hatee] = stepValues(steps, "r4", faults);
  want(isRef(hatee) && target === hatee, `the hater's target was ${target}, not the hatee ${hatee}`);
  for (const [kind, text] of [["Thing_ChangeTID", steps.r2], ["Spawn", steps.r2], ["map thing", steps.load], ["ChangeTid", steps.load]]) {
    const n = (String(text).match(WARNING(kind)) || []).length;
    want(n === 1, `${kind} warned ${n} times, not once`);
  }
  return faults;
}

export const SIDES = [{ name: "vk", launchCvars: { ...MUTE, sv_nomonsters: 0 } }];

export async function judgeLaunch(c, inst, label) {
  const exec = (text) => cap.exec(c, text, { quietMs: 400 });
  await cap.waitTics(c, 10);
  // [Doruk-Aksoy] The map thing's warning prints while the map loads, so a reload is heard whole.
  const load = cap.listen(c);
  await exec("map MAP01");
  await cap.waitInLevel(c, undefined, { pressThrough: true });
  await cap.waitTics(c, 10);
  load.off();
  const steps = { load: load.text(), r1: await exec("puke 1") };
  steps.r2 = await exec("puke 2");
  await cap.waitTics(c, 5);
  steps.r3 = await exec("puke 3");
  steps.r4 = await cap.exec(c, "puke 4", { until: /r4(?: -?\d+){2}/, maxMs: 8000 });
  const faults = judgeRefs(steps);
  return { line: faults.length ? `FAIL ${label}: ${faults.join("; ")}` : `PASS ${label}: references name their actors in TID arguments, ActivatorRef gives the activator's, negative TIDs work, TIDs in the reference range are refused once a map, and a removed actor's reference names nothing`, failed: faults.length ? 1 : 0 };
}


runScenarioIfMain(import.meta.url, () => ({ name: "actorrefs", wad: buildActorRefsPk3(), maps: ["MAP01"], sides: SIDES, judgeLaunch }), compareEachLaunch);
