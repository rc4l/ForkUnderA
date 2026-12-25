// [Doruk-Aksoy] The refs' tools (features/actor-refs, features/acs-queries), single player: exit 0 when fua_SetPointer sets and clears any actor's target, master
// and tracer with the activator left alone, 0 naming no actor, and turns a monster friendly to its new player master; when FQ_DATA and FQ_HASDATA find actors
// by their data, a key set to 0 told from one unset; and when fua_tids lists the TIDs in use and the one a map's barrel shares with a spawned clip.
//
// usage:  node scenarios/reftools.mjs
import { UdmfMap, wad, mapLumps, pk3 } from "../src/udmf.mjs";
import { acsScripts, callFunc, ACSF, PCD, SCRIPT } from "../src/acs.mjs";
import { SPECIAL, THING } from "../src/doomnums.mjs";
import { runScenarioIfMain, compareEachLaunch, MUTE } from "../src/template.mjs";
import * as cap from "../src/capture.mjs";
import { stepValues, isRef } from "./acshandles.mjs";

const ROOM = { heightfloor: 0, heightceiling: 256, texturefloor: "FLOOR4_8", textureceiling: "CEIL3_5", lightlevel: 192 };
export const FN = { GetActorHandle: 24020, HandlePointer: 24022, HandleMatches: 24026, SetActorData: 24032, ClearActorData: 24035, QueryCreate: 24040, QueryClear: 24042,
  QueryFilter: 24043, FindActors: 24045, FoundActor: 24047, TracerCreate: 24050, TraceRule: 24053, SetPointer: 24160 };
export const FQ = { CLASS: 1, DATA: 19, HASDATA: 20 };
export const AAPTR = { TARGET: 2, MASTER: 4, TRACER: 8, FRIENDPLAYER: 0x4000 };
const PTROP_UNSAFEMASTER = 2, TR_ACTOR = 68, TRACE_RECORD = 4;
export const TID = { zombie: 5, imp: 6, barrel: 7, other: 8, plain: 9, none: 99, moved: 500 };
export const STRINGS = ["p1", "p2", " ", "FRIENDLY", "owner", "OWNER", "seen", "never", "ExplosiveBarrel", "Clip"];
const S = Object.fromEntries(STRINGS.map((s, i) => [s, i]));
const FX = (n) => n * 65536;
const G = { zombie: 0, imp: 1, barrel: 2, me: 3, query: 4 };

const fn = (name, ...args) => callFunc(FN[name], args);
const global = (n) => [PCD.PUSHGLOBALVAR, n];
const keep = (n, words) => [...words, PCD.ASSIGNGLOBALVAR, n];
const run = (...calls) => calls.flatMap((c) => [...c, PCD.DROP]);
const zombie = global(G.zombie), imp = global(G.imp), barrel = global(G.barrel), me = global(G.me), q = global(G.query);
const pointer = (who, which) => fn("HandlePointer", who, which);
const same = (l, r) => [...l, ...r, PCD.EQ];
const friendly = (who) => callFunc(ACSF.CheckFlag, [who, S.FRIENDLY]);
// [Doruk-Aksoy] How many actors in the room pass the one filter the query is given.
const found = (...filter) => [...run(fn("QueryClear", q), fn("QueryFilter", q, ...filter)), ...fn("FindActors", q, FX(256), FX(256), 0, FX(2048))];

function logScript(tag, values, before = []) {
  return [...before, PCD.BEGINPRINT, PCD.PUSHNUMBER, S[tag], PCD.PRINTSTRING,
    ...values.flatMap((v) => [PCD.PUSHNUMBER, S[" "], PCD.PRINTSTRING, ...v, PCD.PRINTNUMBER]), PCD.ENDLOG, PCD.TERMINATE];
}

// [Doruk-Aksoy] Each value with what it must log, in order, as a set's effect shows in the values after it.
export const STEPS = {
  p1: [
    ["a monster's monster master is set", fn("SetPointer", zombie, AAPTR.MASTER, imp), 1],
    ["and read back", same(pointer(zombie, AAPTR.MASTER), imp), 1],
    ["with no change of side", friendly(zombie), 0],
    ["a master that would close a loop is dropped", fn("SetPointer", imp, AAPTR.MASTER, zombie), 0],
    ["leaving none", pointer(imp, AAPTR.MASTER), 0],
    ["unless PTROP_UNSAFEMASTER asks for it", fn("SetPointer", imp, AAPTR.MASTER, zombie, PTROP_UNSAFEMASTER), 1],
    ["and 0 clears it", [...run(fn("SetPointer", imp, AAPTR.MASTER, 0)), ...pointer(imp, AAPTR.MASTER)], 0],
    ["a target is set", fn("SetPointer", zombie, AAPTR.TARGET, barrel), 1],
    ["and read back", same(pointer(zombie, AAPTR.TARGET), barrel), 1],
    ["a tracer is set by TIDs", fn("SetPointer", TID.zombie, AAPTR.TRACER, TID.barrel), 1],
    ["and read back", same(pointer(zombie, AAPTR.TRACER), barrel), 1],
    ["a tracer of 0 is refused as an actor", fn("SetPointer", zombie, AAPTR.TRACER, 0), 0],
    ["and is none, not the activator", pointer(zombie, AAPTR.TRACER), 0],
    ["an actor's pointer to itself is refused", fn("SetPointer", zombie, AAPTR.TARGET, zombie), 0],
    ["and cleared", pointer(zombie, AAPTR.TARGET), 0],
    ["a pointer that is none of the three is refused", fn("SetPointer", zombie, 1, barrel), 0],
    ["an actor that isn't there is refused", fn("SetPointer", TID.none, AAPTR.TARGET, barrel), 0],
    ["a player as a monster's master is set", fn("SetPointer", zombie, AAPTR.MASTER, me), 1],
    ["and read back", same(pointer(zombie, AAPTR.MASTER), me), 1],
    ["with the monster friendly", friendly(zombie), 1],
    ["to that player", same(pointer(zombie, AAPTR.FRIENDPLAYER), me), 1],
    ["a barrel's player master is set", fn("SetPointer", barrel, AAPTR.MASTER, me), 1],
    ["with the barrel's side unchanged", friendly(barrel), 0],
    ["the activator's own pointer is set by 0", [...run(fn("SetPointer", 0, AAPTR.TRACER, imp)), ...same(pointer(me, AAPTR.TRACER), imp)], 1],
    ["the activator is still the player", same([PCD.FUA_ACTIVATORREF], me), 1],
  ],
  p2: [
    ["FQ_DATA finds the barrel the player owns", found(FQ.DATA, S.owner, me), 1],
    ["and it is that barrel", same(fn("FoundActor", q, 0), barrel), 1],
    ["FQ_DATA without a value is refused", [...run(fn("QueryClear", q)), ...fn("QueryFilter", q, FQ.DATA, S.owner)], 0],
    ["FQ_HASDATA finds both owned barrels, the key in any case", found(FQ.HASDATA, S.OWNER), 2],
    ["FQ_HASDATA, 0 finds the barrel with no owner", [...run(fn("QueryClear", q), fn("QueryFilter", q, FQ.CLASS, S.ExplosiveBarrel), fn("QueryFilter", q, FQ.HASDATA, S.owner, 0)),
      ...fn("FindActors", q, FX(256), FX(256), 0, FX(2048))], 1],
    ["FQ_DATA of 0 finds only the key set to 0", found(FQ.DATA, S.seen, 0), 1],
    ["FQ_DATA of -1 finds no actor without the key", found(FQ.DATA, S.seen, -1), 0],
    ["a key no actor has is a filter", [...run(fn("QueryClear", q)), ...fn("QueryFilter", q, FQ.HASDATA, S.never)], 1],
    ["finding nothing", found(FQ.HASDATA, S.never), 0],
    ["fua_HandleMatches takes FQ_DATA", fn("HandleMatches", barrel, FQ.DATA, S.owner, me), 1],
    ["a trace rule refuses FQ_DATA without a value", [...keep(5, fn("TracerCreate")), ...fn("TraceRule", global(5), TR_ACTOR, TRACE_RECORD, FQ.DATA, S.owner)], 0],
    ["and takes it with one", fn("TraceRule", global(5), TR_ACTOR, TRACE_RECORD, FQ.DATA, S.owner, me), 1],
    ["a cleared key is found no more", [...run(fn("ClearActorData", barrel, S.owner)), ...found(FQ.DATA, S.owner, me)], 0],
  ],
};

const HANDLES = [...keep(G.zombie, fn("GetActorHandle", TID.zombie)), ...keep(G.imp, fn("GetActorHandle", TID.imp)),
  ...keep(G.barrel, fn("GetActorHandle", TID.barrel)), ...keep(G.me, fn("GetActorHandle", 0))];
export const SCRIPTS = {
  1: logScript("p1", STEPS.p1.map(([, words]) => words), HANDLES),
  2: logScript("p2", STEPS.p2.map(([, words]) => words), [...HANDLES, ...keep(G.query, fn("QueryCreate")),
    ...run(fn("SetActorData", barrel, S.owner, me), fn("SetActorData", fn("GetActorHandle", TID.other), S.owner, zombie), fn("SetActorData", imp, S.seen, 0))]),
  // [Doruk-Aksoy] A clip given the first barrel's TID, and the second barrel moved to a TID of its own.
  3: [...run(callFunc(ACSF.SpawnForced, [S.Clip, FX(100), FX(100), 0, TID.barrel, 0])),
    PCD.PUSHNUMBER, TID.other, PCD.PUSHNUMBER, TID.moved, PCD.LSPEC1 + 1, SPECIAL.Thing_ChangeTID, PCD.TERMINATE],
};

export function buildRefToolsPk3() {
  const scripts = Object.entries(SCRIPTS).map(([number, code]) => ({ code, type: SCRIPT.CLOSED, number: Number(number) }));
  const m = new UdmfMap();
  m.room(0, 0, 512, 512, ROOM, () => ({ side: { texturemiddle: "STARTAN2" } }));
  m.thing({ x: 256, y: 64, angle: 270, type: 1 });
  m.thing({ x: 100, y: 400, angle: 90, type: THING.Zombieman, id: TID.zombie, ambush: true });
  m.thing({ x: 200, y: 400, angle: 90, type: THING.DoomImp, id: TID.imp, ambush: true });
  [TID.barrel, TID.other, TID.plain].forEach((id, k) => m.thing({ x: 300 + 64 * k, y: 300, angle: 0, type: THING.ExplosiveBarrel, id }));
  return pk3([{ name: "maps/MAP01.wad", data: wad(mapLumps("MAP01", m, { behavior: acsScripts(scripts, STRINGS) })) }]);
}

// [Doruk-Aksoy] fua_tids' lines after script 3, for the whole map and for one TID.
export const REPORT = {
  all: ["fua_tids: 6 actors on 5 TIDs in 2 ranges, 1 shared by the map's actors and later ones",
    "  5..9: 5 actors on 4 TIDs, 4 from the map: ExplosiveBarrel 2, Clip 1, DoomImp 1, ZombieMan 1",
    "  500: 1 actor on 1 TID, 0 from the map: ExplosiveBarrel 1",
    "  TID 7 is shared: the map's ExplosiveBarrel 1; given later Clip 1"],
  one: ["fua_tids: 1 actor on 1 TID in 1 range, 0 shared by the map's actors and later ones", "  6: 1 actor on 1 TID, 1 from the map: DoomImp 1"],
};

// [Doruk-Aksoy] What is wrong with each step's log and with each report's lines, a class name being spelled as whichever file named it first spells it.
export function judgeRefTools(steps) {
  const faults = [];
  for (const [tag, values] of Object.entries(STEPS)) {
    const got = stepValues(steps, tag, faults);
    values.forEach(([what, , want], i) => { if (got[i] !== want) faults.push(`${tag}[${i}] (${what}) is ${got[i]}, not ${want}`); });
  }
  for (const [key, want] of Object.entries(REPORT)) {
    const lines = String(steps[key]).split(/\r?\n/).map((l) => l.trimEnd()).filter((l) => l.trim());
    for (const line of want) if (!lines.some((l) => l.trim().toLowerCase() === line.trim().toLowerCase())) faults.push(`fua_tids (${key}) has no line "${line.trim()}": ${lines.join(" | ").slice(0, 400)}`);
    const tids = lines.filter((l) => /^\s*(TID )?-?\d+(\.\.-?\d+)?(:| is shared)/.test(l)).length;
    if (tids !== want.length - 1) faults.push(`fua_tids (${key}) listed ${tids} ranges and shared TIDs, not ${want.length - 1}`);
  }
  return faults;
}

// [Doruk-Aksoy] A locked launch comes up without monsters unless asked.
export const SIDES = [{ name: "vk", launchCvars: { ...MUTE, sv_nomonsters: 0 } }];

export async function judgeLaunch(c, inst, label) {
  const exec = (text) => cap.exec(c, text, { quietMs: 400 });
  await cap.waitTics(c, 10);
  const steps = { p1: await exec("puke 1"), p2: await exec("puke 2") };
  await exec("puke 3");
  await cap.waitTics(c, 2);
  steps.all = await exec("fua_tids");
  steps.one = await exec(`fua_tids ${TID.imp}`);
  const faults = judgeRefTools(steps);
  return { line: faults.length ? `FAIL ${label}: ${faults.join("; ")}` : `PASS ${label}: fua_SetPointer set, cleared and refused pointers and sided a monster with its player master, FQ_DATA and FQ_HASDATA found actors by their data, and fua_tids listed the TIDs in use and the shared one`, failed: faults.length ? 1 : 0 };
}

runScenarioIfMain(import.meta.url, () => ({ name: "reftools", wad: buildRefToolsPk3(), maps: ["MAP01"], sides: SIDES, judgeLaunch }), compareEachLaunch);
