// [Doruk-Aksoy] The actor index (features/actor-refs, Part 3), single player: exit 0 when fua_SetActorIndex gives an actor its index and takes it from its holder,
// ActorIndex (p-code 387 and fua_ActorIndex) and fua_ActorByIndex read it, an index out of range is refused with one warning, FQ_INDEX finds by range,
// a removed actor's index goes free, and the index survives a savegame, a hub map's round trip and the player's travel, each map holding its own.
//
// usage:  node scenarios/actorindex.mjs
import { UdmfMap, wad, mapLumps, pk3 } from "../src/udmf.mjs";
import { acsScripts, callFunc, PCD, SCRIPT } from "../src/acs.mjs";
import { SPECIAL, THING } from "../src/doomnums.mjs";
import { runScenarioIfMain, compareEachLaunch, MUTE } from "../src/template.mjs";
import * as cap from "../src/capture.mjs";
import { stepValues, logged, isRef } from "./acshandles.mjs";

const ROOM = { heightfloor: 0, heightceiling: 256, texturefloor: "FLOOR4_8", textureceiling: "CEIL3_5", lightlevel: 192 };
export const FN = { GetActorHandle: 24020, QueryCreate: 24040, QueryFilter: 24043, FindActors: 24045, SetActorIndex: 24154, ActorIndex: 24155, ActorByIndex: 24156 };
export const FQ_INDEX = 18;
export const BARREL = { a: 5, b: 6, removed: 7, none: 999 };
export const INDEX_LIMIT = 1 << 20;
export const HUB = ["MAP01", "MAP02"];
export const OUTSIDE = "MAP03";
export const STRINGS = ["x1", "x2", "x3", "x4", " "];
const S = Object.fromEntries(STRINGS.map((s, i) => [s, i]));
const FX = (n) => n * 65536;
export const MAPINFO = `cluster 1\n{\n\thub\n}\n\ncluster 2\n{\n}\n\n${HUB.map((m) => `map ${m} "${m}"\n{\n\tcluster = 1\n}\n`).join("\n")}\nmap ${OUTSIDE} "${OUTSIDE}"\n{\n\tcluster = 2\n}\n`;

const fn = (name, ...args) => callFunc(FN[name], args);
const index = (tid) => [PCD.PUSHNUMBER, tid, PCD.FUA_ACTORINDEX];
const handle = (tid) => fn("GetActorHandle", tid);
const global = (n) => [PCD.PUSHGLOBALVAR, n];
const keep = (n, words) => [...words, PCD.ASSIGNGLOBALVAR, n];
// [Doruk-Aksoy] How many actors in the room a query with FQ_INDEX lo[, hi] finds, the query kept in global `g`.
const found = (g, ...range) => [...keep(g, fn("QueryCreate")), ...fn("QueryFilter", global(g), FQ_INDEX, ...range), PCD.DROP,
  ...fn("FindActors", global(g), FX(256), FX(256), 0, FX(2048))];

function logScript(tag, values) {
  return [PCD.BEGINPRINT, PCD.PUSHNUMBER, S[tag], PCD.PRINTSTRING,
    ...values.flatMap((v) => [PCD.PUSHNUMBER, S[" "], PCD.PRINTSTRING, ...v, PCD.PRINTNUMBER]), PCD.ENDLOG, PCD.TERMINATE];
}

// [Doruk-Aksoy] Each script's values, in the order the judge reads them; every value runs in turn, so a set's effect shows in the values after it.
export const SCRIPTS = {
  1: logScript("x1", [
    fn("SetActorIndex", BARREL.a, 3), index(BARREL.a), fn("ActorIndex", BARREL.a), fn("ActorByIndex", 3), handle(BARREL.a),
    fn("SetActorIndex", BARREL.b, 3), index(BARREL.a), index(BARREL.b), fn("ActorByIndex", 3), handle(BARREL.b),
    fn("SetActorIndex", BARREL.a, 9), fn("SetActorIndex", BARREL.removed, 10), fn("SetActorIndex", BARREL.a, INDEX_LIMIT), fn("SetActorIndex", BARREL.a, -1), index(BARREL.a),
    fn("SetActorIndex", 0, 77), index(0), fn("ActorByIndex", 77), [PCD.FUA_ACTIVATORREF],
    found(5, 9, 10), found(6, 3),
    [PCD.PUSHNUMBER, BARREL.removed, PCD.LSPEC1, SPECIAL.Thing_Remove, ...fn("ActorByIndex", 10)], fn("SetActorIndex", BARREL.none, 4),
  ]),
  // [Doruk-Aksoy] On MAP01 again, after a savegame or the hub's round trip.
  2: logScript("x2", [index(BARREL.a), index(BARREL.b), fn("ActorByIndex", 9), handle(BARREL.a), fn("ActorByIndex", 3), handle(BARREL.b), index(0), fn("ActorByIndex", 10)]),
  // [Doruk-Aksoy] On MAP02 of the hub: MAP01's indices are not here, the travelled player's is, and this map's barrel takes 9 for itself.
  3: logScript("x3", [fn("ActorByIndex", 9), index(BARREL.a), index(0), fn("ActorByIndex", 77), [PCD.FUA_ACTIVATORREF], fn("SetActorIndex", BARREL.a, 9), fn("ActorByIndex", 9), handle(BARREL.a)]),
  // [Doruk-Aksoy] Outside the hub: only the player's index came along.
  4: logScript("x4", [fn("ActorByIndex", 9), fn("ActorByIndex", 3), index(0), index(BARREL.a)]),
};

export function buildActorIndexPk3() {
  const scripts = Object.entries(SCRIPTS).map(([number, code]) => ({ code, type: SCRIPT.CLOSED, number: Number(number) }));
  const map = () => {
    const m = new UdmfMap();
    m.room(0, 0, 512, 512, ROOM, () => ({ side: { texturemiddle: "STARTAN2" } }));
    m.thing({ x: 256, y: 64, angle: 90, type: 1 });
    m.thing({ x: 160, y: 300, angle: 0, type: THING.ExplosiveBarrel, id: BARREL.a });
    m.thing({ x: 256, y: 300, angle: 0, type: THING.ExplosiveBarrel, id: BARREL.b });
    m.thing({ x: 352, y: 300, angle: 0, type: THING.ExplosiveBarrel, id: BARREL.removed });
    return m;
  };
  return pk3([...[...HUB, OUTSIDE].map((name) => ({ name: `maps/${name}.wad`, data: wad(mapLumps(name, map(), { behavior: acsScripts(scripts, STRINGS) })) })),
    { name: "mapinfo.txt", data: Buffer.from(MAPINFO, "latin1") }]);
}

export const RANGE_WARNING = /fua_SetActorIndex: an index runs from 1 to 1048575/g;

// [Doruk-Aksoy] What is wrong with MAP01's x2 log, after `when`.
function judgeKept(v, when) {
  const [a, b, by9, refA, by3, refB, player, by10] = v;
  return a === 9 && b === 3 && isRef(by9) && by9 === refA && isRef(by3) && by3 === refB && player === 77 && by10 === 0
    ? [] : [`after ${when} MAP01 read indices ${a} ${b}, holders ${by9}/${refA} and ${by3}/${refB}, the player's ${player} and 10's holder ${by10}, not 9 3, the barrels' references, 77 and 0`];
}

// [Doruk-Aksoy] What is wrong with each step's log.
export function judgeActorIndex(steps) {
  const faults = [];
  const want = (ok, what) => { if (!ok) faults.push(what); };
  const [set3, pcd3, call3, by3, refA, take3, aAfter, bAfter, by3b, refB, set9, set10, tooBig, negative, aStill,
    setPlayer, player, by77, me, found910, found3, removed, noActor] = stepValues(steps, "x1", faults);
  want(set3 === 1 && pcd3 === 3 && call3 === 3 && isRef(by3) && by3 === refA, `giving barrel 5 index 3 gave ${set3}, ActorIndex ${pcd3} and fua_ActorIndex ${call3}, holder ${by3} not ${refA}`);
  want(take3 === 1 && aAfter === 0 && bAfter === 3 && isRef(by3b) && by3b === refB, `barrel 6 taking index 3 gave ${take3}, left barrel 5 at ${aAfter} and 6 at ${bAfter}, holder ${by3b} not ${refB}`);
  want(set9 === 1 && set10 === 1 && tooBig === 0 && negative === 0 && aStill === 9, `indices 9 and 10 gave ${set9} ${set10}, ${INDEX_LIMIT} and -1 gave ${tooBig} ${negative}, leaving barrel 5 at ${aStill}, not 1 1 0 0 9`);
  want(setPlayer === 1 && player === 77 && isRef(by77) && by77 === me, `the player's index 77 gave ${setPlayer}, read ${player}, holder ${by77} not ${me}`);
  want(found910 === 2 && found3 === 1, `FQ_INDEX 9..10 found ${found910} and FQ_INDEX 3 found ${found3}, not 2 and 1`);
  want(removed === 0 && noActor === 0, `a removed barrel's index 10 is held by ${removed}, and indexing no actor gave ${noActor}, not 0 0`);
  const warnings = (String(steps.x1).match(RANGE_WARNING) || []).length;
  want(warnings === 1, `two indices out of range printed ${warnings} warnings, not 1`);
  // [Doruk-Aksoy] Script 2's log, from the step `key`.
  const second = (key) => {
    const v = logged(steps[key], "x2");
    if (!v) faults.push(`script x2 logged nothing at ${key} (${String(steps[key]).trim().slice(0, 100)})`);
    return v || [];
  };
  faults.push(...judgeKept(second("x2saved"), "a savegame"));
  const [away9, mapA, travelled, by77b, me2, setHere, here9, hereA] = stepValues(steps, "x3", faults);
  want(away9 === 0 && mapA === 0 && travelled === 77 && isRef(by77b) && by77b === me2 && setHere === 1 && isRef(here9) && here9 === hereA,
    `on MAP02 index 9's holder was ${away9}, its barrel's index ${mapA}, the player's ${travelled} held by ${by77b} not ${me2}, and its barrel taking 9 gave ${setHere} and holder ${here9} not ${hereA}`);
  faults.push(...judgeKept(second("x2hub"), "the hub's round trip"));
  const [out9, out3, outPlayer, outA] = stepValues(steps, "x4", faults);
  want(out9 === 0 && out3 === 0 && outPlayer === 77 && outA === 0, `outside the hub indices 9 and 3 are held by ${out9} ${out3}, the player's is ${outPlayer} and the barrel's ${outA}, not 0 0 77 0`);
  return faults;
}

export const SIDES = [{ name: "vk", launchCvars: { ...MUTE } }];

export async function judgeLaunch(c, inst, label) {
  const exec = (text) => cap.exec(c, text, { quietMs: 400 });
  const enter = async (text) => {
    await exec(text);
    await cap.waitInLevel(c, undefined, { pressThrough: true });
    await cap.waitTics(c, 5);
  };
  await cap.waitTics(c, 10);
  const steps = { x1: await exec("puke 1") };
  await exec("save fuactl_actorindex.zds");
  await cap.waitTics(c, 10);
  await enter("load fuactl_actorindex.zds");
  steps.x2saved = await exec("puke 2");
  await enter("changemap MAP02");
  steps.x3 = await exec("puke 3");
  await enter("changemap MAP01");
  steps.x2hub = await exec("puke 2");
  await enter(`changemap ${OUTSIDE}`);
  steps.x4 = await exec("puke 4");
  const faults = judgeActorIndex(steps);
  return { line: faults.length ? `FAIL ${label}: ${faults.join("; ")}` : `PASS ${label}: indices are given, taken over, read by p-code and call, refused out of range with one warning, found by FQ_INDEX, freed with their actor, and kept through a savegame, a hub's round trip and the player's travel`, failed: faults.length ? 1 : 0 };
}

runScenarioIfMain(import.meta.url, () => ({ name: "actorindex", wad: buildActorIndexPk3(), maps: ["MAP01"], sides: SIDES, judgeLaunch }), compareEachLaunch);
