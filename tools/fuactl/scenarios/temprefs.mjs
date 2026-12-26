// [Doruk-Aksoy] Temporary references (features/actor-refs, FUA_TEMPREF), single player: exit 0 when a spawn with FUA_TEMPREF gives a reference its script sets the actor up by,
// which is stale a tic later though the actor lives on, never names a later actor, and leaves no slot behind; when an FUA_EFFECT set up by one becomes a record with that
// scale and speed and draws nothing from the game's stream, where a FUA_NEWREF one stays an actor and draws; and when data, an index, a pointer read of its handle, fua_LastSpawned or
// ActivatorRef makes the reference last.
//
// usage:  node scenarios/temprefs.mjs
import { UdmfMap, wad, mapLumps, pk3 } from "../src/udmf.mjs";
import { acsScripts, callFunc, ACSF, PCD, SCRIPT } from "../src/acs.mjs";
import { runScenarioIfMain, compareEachLaunch, MUTE } from "../src/template.mjs";
import * as cap from "../src/capture.mjs";
import { stepValues, isRef } from "./acshandles.mjs";
import { parseEffects, drawFaults } from "./effects.mjs";
import { REFUSAL } from "./spawnrefs.mjs";

const ROOM = { heightfloor: 0, heightceiling: 256, texturefloor: "FLOOR4_8", textureceiling: "CEIL3_5", lightlevel: 192 };
export const NEWREF = -2147483648, TEMPREF = -2146959360;
export const FN = { SetActivator: 12, GetActorHandle: 24020, HandleValid: 24021, SetActorData: 24032, GetActorData: 24033, LastSpawned: 24147, SetActorIndex: 24154 };
export const STREAM = "ZxTempRef", INDEX = 7, DATA = 42, BURST = 20;
const APROP_SCALEX = 29, FX = (n) => Math.round(n * 65536);
// [Doruk-Aksoy] The effect's push east, in units a tic, and where it starts.
export const SPEED = 4, START = 128;
export const STRINGS = ["t1", "t2", "t3", "t4", "t5", " ", "ZxTempFx", "ZxTempDraws", "ExplosiveBarrel", "zx_key"];
const S = Object.fromEntries(STRINGS.map((s, i) => [s, i]));

// [Doruk-Aksoy] ZxTempFx shows C when its script's scale reached it and B if not; ZxTempDraws draws a game stream each tic it is an actor.
export const DECORATE = `actor ZxTempFx\n{\n  FUA_EFFECT\n  +NOINTERACTION\n  States\n  {\n  Spawn:\n    BAL1 A 2\n    BAL1 A 0 A_JumpIf(scalex == 0.5, "Scaled")\n    BAL1 B -1\n    Stop\n  Scaled:\n    BAL1 C -1\n    Stop\n  }\n}\n`
  + `actor ZxTempDraws\n{\n  FUA_EFFECT\n  +NOINTERACTION\n  States\n  {\n  Spawn:\n    BAL1 A 1\n    BAL1 A 1 A_SetScale(FRandom[${STREAM}](0.5, 1.0))\n    Goto Spawn+1\n  }\n}\n`;

const global = (n) => [PCD.PUSHGLOBALVAR, n];
const keep = (n, words) => [...words, PCD.ASSIGNGLOBALVAR, n];
const spawn = (cls, x, newtid, y = 384) => callFunc(ACSF.SpawnForced, [S[cls], FX(x), FX(y), FX(32), newtid, 0]);
const valid = (n) => callFunc(FN.HandleValid, [global(n)]);
const isClass = (n, cls) => callFunc(ACSF.CheckActorClass, [global(n), S[cls]]);
const log = (tag, values) => [PCD.BEGINPRINT, PCD.PUSHNUMBER, S[tag], PCD.PRINTSTRING,
  ...values.flatMap((v) => [PCD.PUSHNUMBER, S[" "], PCD.PRINTSTRING, ...v, PCD.PRINTNUMBER]), PCD.ENDLOG, PCD.TERMINATE];
const wait = [PCD.DELAYDIRECT, 1];

// [Doruk-Aksoy] How each lasting barrel is asked for in the tic it spawns, its reference in global 10 + its place.
export const LASTING = {
  "fua_SetActorData": (g) => [...callFunc(FN.SetActorData, [global(g), S.zx_key, DATA]), PCD.DROP],
  "fua_SetActorIndex": (g) => [...callFunc(FN.SetActorIndex, [global(g), INDEX]), PCD.DROP],
  "fua_GetActorHandle": (g) => [...callFunc(FN.GetActorHandle, [global(g)]), PCD.DROP],
  "fua_LastSpawned": () => [...callFunc(FN.LastSpawned, []), PCD.DROP],
  "ActivatorRef": (g) => [...callFunc(FN.SetActivator, [global(g)]), PCD.DROP, PCD.FUA_ACTIVATORREF, PCD.DROP],
};
const HOW = Object.values(LASTING);

export const SCRIPTS = {
  // [Doruk-Aksoy] An effect scaled and pushed by its temporary reference, read before and after a tic.
  1: [...keep(0, spawn("ZxTempFx", START, TEMPREF)),
    ...global(0), PCD.PUSHNUMBER, APROP_SCALEX, PCD.PUSHNUMBER, FX(0.5), PCD.SETACTORPROPERTY,
    ...callFunc(ACSF.SetActorVelocity, [global(0), FX(SPEED), 0, 0, 0, 0]), PCD.DROP,
    ...keep(1, valid(0)), ...keep(2, isClass(0, "ZxTempFx")), ...wait,
    ...log("t1", [global(0), global(1), global(2), valid(0), isClass(0, "ZxTempFx")])],
  // [Doruk-Aksoy] A barrel lives on past its reference, which the next actors to take slots never answer to.
  2: [...keep(3, spawn("ExplosiveBarrel", 192, TEMPREF, 128)), ...keep(4, valid(3)), ...wait, ...keep(5, valid(3)),
    ...keep(6, spawn("ExplosiveBarrel", 256, NEWREF, 128)), ...keep(7, spawn("ExplosiveBarrel", 320, NEWREF, 128)), ...wait,
    ...log("t2", [global(3), global(4), global(5), valid(3), global(6), global(7), valid(6), valid(7), [PCD.PUSHNUMBER, S.ExplosiveBarrel, PCD.PUSHNUMBER, 0, PCD.THINGCOUNTNAME]])],
  // [Doruk-Aksoy] Each way of asking for the actor again makes its reference last, its data with it.
  3: [...HOW.flatMap((ask, i) => [...keep(10 + i, spawn("ExplosiveBarrel", 192 + 64 * i, TEMPREF, 256)), ...ask(10 + i)]), PCD.DELAYDIRECT, 3,
    ...log("t3", [...HOW.map((_, i) => valid(10 + i)), callFunc(FN.GetActorData, [global(10), S.zx_key, -1])])],
  // [Doruk-Aksoy] The drawing effect by a temporary reference, then by a lasting one.
  4: [...spawn("ZxTempDraws", 128, TEMPREF), PCD.DROP, ...log("t4", [[PCD.PUSHNUMBER, 1]])],
  5: [...keep(8, spawn("ZxTempDraws", 192, NEWREF)), ...log("t5", [global(8)])],
  6: [...Array.from({ length: BURST }, (_, i) => [...spawn("ZxTempFx", 128 + 8 * i, TEMPREF, 448), PCD.DROP]).flat(), PCD.TERMINATE],
};

export function buildTempRefsPk3() {
  const m = new UdmfMap();
  m.room(0, 0, 1024, 512, ROOM, () => ({ side: { texturemiddle: "STARTAN2" } }));
  m.thing({ x: 64, y: 64, angle: 90, type: 1 });
  const scripts = Object.entries(SCRIPTS).map(([number, code]) => ({ code, type: SCRIPT.CLOSED, number: Number(number) }));
  return pk3([{ name: "maps/MAP01.wad", data: wad(mapLumps("MAP01", m, { behavior: acsScripts(scripts, STRINGS, { enhanced: true }) })) }, { name: "DECORATE", data: DECORATE }]);
}

export const liveSlots = (text) => Number(/fua_handles: live (\d+)/.exec(String(text))?.[1]);

// [Doruk-Aksoy] What is wrong with the scripts' logs, the listed effects and the table's counts before and after a burst.
export function judgeTempRefs({ steps, effects, live }) {
  const faults = [];
  const want = (ok, what) => { if (!ok) faults.push(what); };
  const [ref, before, cls, after, clsAfter] = stepValues(steps, "t1", faults);
  want(isRef(ref) && before === 1 && cls === 1, `SpawnForced with FUA_TEMPREF gave ${ref} (valid ${before}, its class ${cls}), not a reference to the effect`);
  want(after === 0 && clsAfter === 0, `a tic later the effect's reference read valid ${after} and its class ${clsAfter}, not 0 0`);
  const fx = effects.rows.filter((r) => r.cls === "ZxTempFx" && Math.abs(r.y - 384) < 1);
  want(fx.length === 1 && fx[0].kind === "record", `the effect is ${fx.map((r) => r.kind).join(", ") || "gone"}, not one record`);
  want(fx.length === 1 && fx[0].frame.endsWith("C") && fx[0].x > START + SPEED, `the effect shows ${fx[0]?.frame} at x ${fx[0]?.x}, not its script's scale (C) and speed`);
  const [barrel, held, gone, stillGone, next, nextToo, nextValid, nextTooValid, count] = stepValues(steps, "t2", faults);
  want(isRef(barrel) && held === 1 && gone === 0 && stillGone === 0, `a barrel's reference ${barrel} read valid ${held}, then ${gone} and ${stillGone}, not 1 0 0`);
  want(count === 3, `${count} barrels stand, not 3: the reference's end took its actor`);
  want(nextValid === 1 && nextTooValid === 1 && new Set([barrel, next, nextToo]).size === 3, `the next barrels took ${next} and ${nextToo} (valid ${nextValid} ${nextTooValid}), not references of their own beside ${barrel}`);
  const lasting = stepValues(steps, "t3", faults);
  Object.keys(LASTING).forEach((name, i) => want(lasting[i] === 1, `a reference ${name} asked for again read valid ${lasting[i]} three tics later, not 1`));
  want(lasting[HOW.length] === DATA, `the value set through a temporary reference read ${lasting[HOW.length]}, not ${DATA}`);
  want(isRef(stepValues(steps, "t5", faults)[0]), "the drawing effect with FUA_NEWREF gave no reference");
  faults.push(...drawFaults({ moved: [], held: [STREAM] }, ...steps.temp).map((f) => `with FUA_TEMPREF ${f}`));
  faults.push(...drawFaults({ moved: [STREAM], held: [] }, ...steps.kept).map((f) => `with FUA_NEWREF ${f}`));
  want(live[0] >= 0 && live[0] === live[1], `${BURST} effects set up by temporary references took the table from ${live[0]} live slots to ${live[1]}`);
  for (const [tag, text] of Object.entries(steps)) want(!REFUSAL.test(String(text)), `step ${tag} printed a refusal: FUA_TEMPREF must give no TID silently`);
  return faults;
}

export const SIDES = [{ name: "vk", launchCvars: { ...MUTE } }];

const rngDump = async (c) => { const r = await c.rpc("sim.rngdump", {}); return r.result || r; };

export async function judgeLaunch(c, _inst, label) {
  const run = (n) => cap.exec(c, `puke ${n}`, n < 6 ? { until: new RegExp(`t${n}(?: -?\\d+)+`), maxMs: 8000 } : { quietMs: 400 });
  // [Doruk-Aksoy] The game's streams around a script and the tics after it.
  const around = async (tag, n) => { const first = await rngDump(c); steps[tag] = await run(n); await cap.waitTics(c, 20); return [first, await rngDump(c)]; };
  const steps = {};
  await cap.waitTics(c, 10);
  for (const n of [1, 2, 3]) steps[`t${n}`] = await run(n);
  await cap.waitTics(c, 10);
  const effects = parseEffects(await cap.exec(c, "fua_dev_effects list", { quietMs: 400 }));
  steps.temp = await around("t4", 4);
  steps.kept = await around("t5", 5);
  const live = [liveSlots(await cap.exec(c, "fua_handles", { quietMs: 300 }))];
  await run(6);
  await cap.waitTics(c, 5);
  live.push(liveSlots(await cap.exec(c, "fua_handles", { quietMs: 300 })));
  const faults = judgeTempRefs({ steps, effects, live });
  return { line: faults.length ? `FAIL ${label}: ${faults.join("; ")}` : `PASS ${label}: FUA_TEMPREF's references served their script's tic and ended, their effects became records, and each one asked for again lasted`, failed: faults.length ? 1 : 0 };
}

runScenarioIfMain(import.meta.url, () => ({ name: "temprefs", wad: buildTempRefsPk3(), maps: ["MAP01"], sides: SIDES, judgeLaunch }), compareEachLaunch);
