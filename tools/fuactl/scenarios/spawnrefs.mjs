// [Doruk-Aksoy] Spawn references (features/actor-refs, Part 2), single player: exit 0 when FUA_NEWREF as the newtid makes each counting spawn
// (Spawn, SpawnForced, SpawnSpot, SpawnSpotForced, SpawnSpotFacing, SpawnSpotFacingForced, Thing_Spawn, Thing_SpawnNoFog, Thing_SpawnFacing) return its
// actor's reference with no TID and no warning, and fua_LastSpawned reads what the script's last spawning call made (SpawnProjectile, LineAttack's puff,
// fua_SpawnIntercept, every spot of a multi-spot SpawnSpot, a missile that bursts as it spawns), across a Delay, until the next spawning call starts a new list.
//
// usage:  node scenarios/spawnrefs.mjs
import { UdmfMap, wad, mapLumps, pk3 } from "../src/udmf.mjs";
import { acsScripts, callFunc, ACSF, PCD, SCRIPT } from "../src/acs.mjs";
import { THING, SPECIAL } from "../src/doomnums.mjs";
import { runScenarioIfMain, compareEachLaunch, MUTE } from "../src/template.mjs";
import * as cap from "../src/capture.mjs";
import { stepValues, isRef } from "./acshandles.mjs";

const ROOM = { heightfloor: 0, heightceiling: 256, texturefloor: "FLOOR4_8", textureceiling: "CEIL3_5", lightlevel: 192 };
export const NEWREF = -2147483648;
export const FN = { SetActivator: 12, SpawnSpotFacingForced: 21, SpawnIntercept: 24014, LastSpawned: 24147, LastSpawnedCount: 24148 };
const OP = { SPAWN: 149, SPAWNSPOT: 151, SPAWNSPOTFACING: 289, ACTIVATORTID: 248, LSPEC5RESULT: 263 };
const SPECIALS = { Thing_Spawn: 135, Thing_SpawnNoFog: 137, Thing_SpawnFacing: 139 };
const BARREL_SPAWNID = 125;
// [Doruk-Aksoy] One spot a form, so no spawn is blocked by the one before; the last three spots share a TID.
export const SPOT = { forms: [30, 31, 32, 33, 34, 35, 36, 37, 38], projectile: 39, multi: 40, burst: 41, gone: 42, none: 99 };
export const TID_KEPT = 50;
export const STRINGS = ["s1", "s2", "s3", "s4", "s5", "s6", " ", "ExplosiveBarrel", "DoomImpBall", "BulletPuff"];
const S = Object.fromEntries(STRINGS.map((s, i) => [s, i]));
const FX = (n) => n * 65536;

const global = (n) => [PCD.PUSHGLOBALVAR, n];
const keep = (n, words) => [...words, PCD.ASSIGNGLOBALVAR, n];
const push = (v) => (Array.isArray(v) ? v : [PCD.PUSHNUMBER, v]);
const last = (i) => callFunc(FN.LastSpawned, i === undefined ? [] : [i]);
const lastCount = callFunc(FN.LastSpawnedCount, []);
const isClass = (ref, cls) => callFunc(ACSF.CheckActorClass, [push(ref), S[cls]]);
const tidOf = (ref) => [...callFunc(FN.SetActivator, [push(ref)]), PCD.DROP, OP.ACTIVATORTID];
// [Doruk-Aksoy] SpawnProjectile of an imp's ball at a spot, 10 units a tic along a byte angle, with no TID.
const shoot = (spot, angle) => [spot, S.DoomImpBall, angle, 80, 0, 0, 0].flatMap(push).concat(PCD.SPAWNPROJECTILE);
const special = (n, args) => [...args.flatMap(push), OP.LSPEC5RESULT, n];

// [Doruk-Aksoy] Each counting form spawning a barrel at its own spot with FUA_NEWREF.
const FORMS = [
  (spot) => [PCD.PUSHNUMBER, S.ExplosiveBarrel, PCD.PUSHNUMBER, FX(128 + 64 * spot - 64 * 30), PCD.PUSHNUMBER, FX(448), PCD.PUSHNUMBER, 0, PCD.PUSHNUMBER, NEWREF, PCD.PUSHNUMBER, 0, OP.SPAWN],
  (spot) => callFunc(ACSF.SpawnForced, [S.ExplosiveBarrel, FX(128 + 64 * spot - 64 * 30), FX(448), 0, NEWREF, 0]),
  (spot) => [PCD.PUSHNUMBER, S.ExplosiveBarrel, PCD.PUSHNUMBER, spot, PCD.PUSHNUMBER, NEWREF, PCD.PUSHNUMBER, 0, OP.SPAWNSPOT],
  (spot) => callFunc(ACSF.SpawnSpotForced, [S.ExplosiveBarrel, spot, NEWREF, 0]),
  (spot) => [PCD.PUSHNUMBER, S.ExplosiveBarrel, PCD.PUSHNUMBER, spot, PCD.PUSHNUMBER, NEWREF, OP.SPAWNSPOTFACING],
  (spot) => callFunc(FN.SpawnSpotFacingForced, [S.ExplosiveBarrel, spot, NEWREF]),
  (spot) => special(SPECIALS.Thing_Spawn, [spot, BARREL_SPAWNID, 0, NEWREF, 0]),
  (spot) => special(SPECIALS.Thing_SpawnNoFog, [spot, BARREL_SPAWNID, 0, NEWREF, 0]),
  (spot) => special(SPECIALS.Thing_SpawnFacing, [spot, BARREL_SPAWNID, 1, NEWREF, 0]),
];
export const FORM_NAMES = ["Spawn", "SpawnForced", "SpawnSpot", "SpawnSpotForced", "SpawnSpotFacing", "SpawnSpotFacingForced", "Thing_Spawn", "Thing_SpawnNoFog", "Thing_SpawnFacing"];

function logScript(tag, values, before = []) {
  return [...before, PCD.BEGINPRINT, PCD.PUSHNUMBER, S[tag], PCD.PRINTSTRING,
    ...values.flatMap((v) => [PCD.PUSHNUMBER, S[" "], PCD.PRINTSTRING, ...v, PCD.PRINTNUMBER]), PCD.ENDLOG, PCD.TERMINATE];
}

// [Doruk-Aksoy] Globals 0-8 hold each form's result, and 21-38 the fua_LastSpawned and count read straight after it.
const LAST_AT = 21;
export const SCRIPTS = {
  // [Doruk-Aksoy] Per form: its result, whether that is a barrel, and the fua_LastSpawned and count read straight after it.
  1: logScript("s1", FORMS.flatMap((_, i) => [global(i), isClass(global(i), "ExplosiveBarrel"), global(LAST_AT + 2 * i), global(LAST_AT + 2 * i + 1)]),
    FORMS.flatMap((form, i) => [...keep(i, form(SPOT.forms[i])), ...keep(LAST_AT + 2 * i, last()), ...keep(LAST_AT + 2 * i + 1, lastCount)])),
  2: logScript("s2", FORMS.map((_, i) => tidOf(global(i)))),
  // [Doruk-Aksoy] SpawnProjectile, LineAttack's puff and fua_SpawnIntercept, which return no actor: each one's fua_LastSpawned, its class and the count.
  3: logScript("s3", [global(10), isClass(global(10), "DoomImpBall"), global(11), global(12), isClass(global(12), "BulletPuff"), global(13), global(14), isClass(global(14), "DoomImpBall"), global(15)], [
    PCD.PUSHNUMBER, SPOT.projectile, PCD.PUSHNUMBER, S.DoomImpBall, PCD.PUSHNUMBER, 0, PCD.PUSHNUMBER, 80, PCD.PUSHNUMBER, 0, PCD.PUSHNUMBER, 0, PCD.PUSHNUMBER, NEWREF, PCD.SPAWNPROJECTILE,
    ...keep(10, last()), ...keep(11, lastCount),
    ...callFunc(ACSF.LineAttack, [0, 0, 0, 1, S.BulletPuff]), PCD.DROP,
    ...keep(12, last()), ...keep(13, lastCount),
    ...callFunc(FN.SpawnIntercept, [global(0), global(1), S.DoomImpBall, FX(10)]), PCD.DROP,
    ...keep(14, last()), ...keep(15, lastCount)]),
  // [Doruk-Aksoy] A multi-spot SpawnSpotForced: its result, the count, each spot's in order, one past the list, then the same after a Delay.
  4: logScript("s4", [global(16), lastCount, last(0), last(1), last(2), last(3), last()],
    [...keep(16, callFunc(ACSF.SpawnSpotForced, [S.ExplosiveBarrel, SPOT.multi, NEWREF, 0])), PCD.DELAYDIRECT, 3]),
  // [Doruk-Aksoy] The next spawning call starts a new list: a TID spawn gives its count and keeps its TID, then a spawn at no spot empties the list.
  5: logScript("s5", [global(17), global(18), global(19), [PCD.PUSHNUMBER, 0, PCD.PUSHNUMBER, TID_KEPT, PCD.THINGCOUNT], global(20), lastCount, last()], [
    ...keep(17, callFunc(ACSF.SpawnSpotForced, [S.ExplosiveBarrel, SPOT.forms[0], TID_KEPT, 0])), ...keep(18, last()), ...keep(19, lastCount),
    ...keep(20, special(SPECIALS.Thing_Spawn, [SPOT.none, BARREL_SPAWNID, 0, NEWREF, 0]))]),
  // [Doruk-Aksoy] A ball that bursts in a wall as it spawns, still there with its speed gone, then one a horizon line removes at once.
  6: logScript("s6", [global(40), isClass(global(40), "DoomImpBall"), callFunc(ACSF.GetActorVelY, [global(40)]), global(41), global(42), global(43)], [
    ...shoot(SPOT.burst, 64), ...keep(40, last()), ...keep(41, lastCount),
    ...shoot(SPOT.gone, 128), ...keep(42, last()), ...keep(43, lastCount)]),
};

export function buildSpawnRefsPk3() {
  const scripts = Object.entries(SCRIPTS).map(([number, code]) => ({ code, type: SCRIPT.CLOSED, number: Number(number) }));
  const m = new UdmfMap();
  m.room(0, 0, 1024, 512, ROOM, (edge) => ({ side: { texturemiddle: "STARTAN2" }, line: edge === "west" ? { special: SPECIAL.Line_Horizon } : {} }));
  m.thing({ x: 128, y: 64, angle: 90, type: 1 });
  SPOT.forms.forEach((id, k) => m.thing({ x: 128 + 64 * k, y: 448, angle: 0, type: THING.MapSpot, id }));
  m.thing({ x: 900, y: 256, angle: 0, type: THING.MapSpot, id: SPOT.projectile });
  m.thing({ x: 800, y: 506, angle: 0, type: THING.MapSpot, id: SPOT.burst });
  m.thing({ x: 6, y: 400, angle: 0, type: THING.MapSpot, id: SPOT.gone });
  for (const x of [700, 800, 900]) m.thing({ x, y: 64, angle: 0, type: THING.MapSpot, id: SPOT.multi });
  return pk3([{ name: "maps/MAP01.wad", data: wad(mapLumps("MAP01", m, { behavior: acsScripts(scripts, STRINGS) })) }]);
}

export const REFUSAL = /is an actor reference in FUA, so it was not given/;

// [Doruk-Aksoy] What is wrong with each step's log, and any refusal the console printed.
export function judgeSpawnRefs(steps) {
  const faults = [];
  const want = (ok, what) => { if (!ok) faults.push(what); };
  const s1 = stepValues(steps, "s1", faults);
  FORM_NAMES.forEach((name, i) => {
    const [ref, barrel, lastRef, n] = s1.slice(4 * i, 4 * i + 4);
    want(isRef(ref) && barrel === 1, `${name} with FUA_NEWREF gave ${ref} (a barrel: ${barrel}), not a barrel's reference`);
    want(lastRef === ref && n === 1, `after ${name} fua_LastSpawned gave ${lastRef} and its count ${n}, not ${ref} and 1`);
  });
  const s2 = stepValues(steps, "s2", faults);
  FORM_NAMES.forEach((name, i) => want(s2[i] === 0, `${name} with FUA_NEWREF gave its actor TID ${s2[i]}, not 0`));
  const [projectile, isBall, projectileN, puff, isPuff, puffN, intercept, isInterceptBall, interceptN] = stepValues(steps, "s3", faults);
  want(isRef(projectile) && isBall === 1 && projectileN === 1, `after SpawnProjectile fua_LastSpawned gave ${projectile} (a DoomImpBall: ${isBall}, count ${projectileN}), not its ball`);
  want(isRef(puff) && isPuff === 1 && puffN === 1, `after LineAttack fua_LastSpawned gave ${puff} (a BulletPuff: ${isPuff}, count ${puffN}), not its puff`);
  want(isRef(intercept) && isInterceptBall === 1 && interceptN === 1, `after fua_SpawnIntercept fua_LastSpawned gave ${intercept} (a DoomImpBall: ${isInterceptBall}, count ${interceptN}), not its ball`);
  const [multi, multiN, first, second, third, past, afterDelay] = stepValues(steps, "s4", faults);
  want(isRef(multi) && multiN === 3, `a SpawnSpotForced at three spots gave ${multi} and a count of ${multiN}, not a reference and 3`);
  want([first, second, third].every(isRef) && new Set([first, second, third]).size === 3 && third === multi && past === 0,
    `its spawns read ${first} ${second} ${third} and past the list ${past}, not three references ending in ${multi}, then 0`);
  want(afterDelay === multi, `after a Delay fua_LastSpawned gave ${afterDelay}, not ${multi}`);
  const [kept, keptRef, keptN, keptCount, nowhere, emptyN, emptyLast] = stepValues(steps, "s5", faults);
  want(kept === 1 && keptN === 1 && isRef(keptRef) && keptRef !== multi && keptCount === 1,
    `a spawn with TID ${TID_KEPT} gave ${kept}, fua_LastSpawned ${keptRef} (count ${keptN}) and the TID counted ${keptCount}, not 1, a new reference (count 1) and 1`);
  want(nowhere === 0 && emptyN === 0 && emptyLast === 0, `a Thing_Spawn at no spot gave ${nowhere} and left a count of ${emptyN} and fua_LastSpawned ${emptyLast}, not 0 0 0`);
  const [burst, isBurstBall, burstSpeed, burstN, gone, goneN] = stepValues(steps, "s6", faults);
  want(isRef(burst) && isBurstBall === 1 && burstSpeed === 0 && burstN === 1,
    `after a SpawnProjectile that burst in a wall fua_LastSpawned gave ${burst} (a DoomImpBall: ${isBurstBall}, speed ${burstSpeed}, count ${burstN}), not its stopped ball`);
  want(gone === 0 && goneN === 0, `after a SpawnProjectile a horizon line removed fua_LastSpawned gave ${gone} and a count of ${goneN}, not 0 0`);
  for (const [tag, text] of Object.entries(steps))
    want(!REFUSAL.test(String(text)), `step ${tag} printed a refusal: FUA_NEWREF must give no TID silently`);
  return faults;
}

export const SIDES = [{ name: "vk", launchCvars: { ...MUTE } }];

export async function judgeLaunch(c, inst, label) {
  const exec = (text) => cap.exec(c, text, { quietMs: 400 });
  await cap.waitTics(c, 10);
  await exec("map MAP01");
  await cap.waitInLevel(c, undefined, { pressThrough: true });
  await cap.waitTics(c, 10);
  const steps = { s1: await exec("puke 1") };
  steps.s2 = await exec("puke 2");
  steps.s3 = await exec("puke 3");
  steps.s4 = await cap.exec(c, "puke 4", { until: /s4(?: -?\d+){7}/, maxMs: 8000 });
  steps.s5 = await exec("puke 5");
  steps.s6 = await exec("puke 6");
  const faults = judgeSpawnRefs(steps);
  return { line: faults.length ? `FAIL ${label}: ${faults.join("; ")}` : `PASS ${label}: FUA_NEWREF gives every counting spawn's reference with no TID, and fua_LastSpawned reads each spawning call's actors until the next`, failed: faults.length ? 1 : 0 };
}

runScenarioIfMain(import.meta.url, () => ({ name: "spawnrefs", wad: buildSpawnRefsPk3(), maps: ["MAP01"], sides: SIDES, judgeLaunch }), compareEachLaunch);
