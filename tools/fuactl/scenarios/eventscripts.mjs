// [Doruk-Aksoy] Typed ACS scripts and damage events (features/event-scripts) in single player: exit 0 when two libraries' OPEN, ENTER, EVENT and KILL scripts start in module and script order, a damage event's scripts
// [Doruk-Aksoy] read its three actors at once and after a delay, nested, removed and morphed ones included, a handler halves and cancels damage to a monster and an armored player, and MAPINFO's fua_eventscript keeps a script to its events.
//
// usage:  node scenarios/eventscripts.mjs [port]
import fs from "node:fs";
import path from "node:path";
import { fileURLToPath } from "node:url";
import { UdmfMap, wad, mapLumps, pk3 } from "../src/udmf.mjs";
import { runScenarioIfMain, FREEDOOM2, MUTE } from "../src/template.mjs";
import { launchInstance, stopInstance, slashed } from "../src/launch.mjs";
import { attach } from "../src/session.mjs";
import { waitForFile } from "../src/fixtures.mjs";
import { readEngineLog } from "../src/netplay.mjs";
import { tempDir } from "../src/tempdir.mjs";
import { parseSimTrace } from "../src/simtrace.mjs";
import * as cap from "../src/capture.mjs";

export const MODE = { LOG: 0, POINTERS: 1, NESTED: 2, HALF: 3, ZERO: 4, REMOVE: 5, MORPH: 6 };
export const EVENT = { CHAT: 8, SPAWNED: 10, DAMAGED: 11, PREMOD: 12, LEVEL_INIT: 16 };
export const TID = { PLAYER: 1, POST: 10, SECOND: 11, SHOT: 12, SPAWNED: 13, KILLED: 14, SHOOTER: 20, OTHER: 21, MISSILE: 30 };
const ED = { ZXEventPost: 15300, ZXEventHand: 15301 };
const ROOM = { heightfloor: 0, heightceiling: 160, texturefloor: "FLOOR4_8", textureceiling: "CEIL3_5", lightlevel: 192 };

export const DECORATE = `actor ZXEventPost ${ED.ZXEventPost}
{
  Monster
  +NOBLOOD +DONTTHRUST +NOPAIN +USEDAMAGEEVENTSCRIPT +USEKILLSCRIPTS
  Radius 16
  Height 56
  Health 1000
  states
  {
  Spawn:
    POSS A -1
    stop
  Death:
    POSS L -1
    stop
  }
}
actor ZXEventHand ${ED.ZXEventHand}
{
  Radius 16
  Height 56
  states
  {
  Spawn:
    POSS B -1
    stop
  }
}
actor ZXEventShot
{
  Projectile
  Radius 4
  Height 8
  Speed 20
  Damage (9)
  states
  {
  Spawn:
    PUFF A -1
    stop
  Death:
    PUFF B 1
    stop
  }
}
actor ZXEventSpawned
{
  +NOGRAVITY +USESPAWNEVENTSCRIPT
  states
  {
  Spawn:
    PUFF A -1
    stop
  }
}
actor ZXEventPlayer : DoomPlayer { +USEDAMAGEEVENTSCRIPT }
`;

// [Doruk-Aksoy] The event scripts in the order they start, the clientside one last, which runs here as any other in single player.
export const ORDER = ["onenamed", "one40", "twonamed", "two50", "cs"];
const PLAYERS = 'playerclasses = "ZXEventPlayer"';
// [Doruk-Aksoy] The "listed" launch's lines: a name in other case, a number listed twice, an event no engine has and a script that is not loaded.
export const LISTED = ['fua_eventscript = "zxONEnamed", "GAMEEVENT_ACTOR_DAMAGED"', 'fua_eventscript = "40", "GAMEEVENT_CHAT"',
  'fua_eventscript = "40", "GAMEEVENT_NO_SUCH", "GAMEEVENT_ACTOR_SPAWNED"', 'fua_eventscript = "not loaded", "GAMEEVENT_CHAT"'];
export const NO_PREMOD = ["ZxOneNamed", "40", "ZxTwoNamed", "50", "52"].map((s) => `fua_eventscript = "${s}", "GAMEEVENT_ACTOR_DAMAGED"`);
export const mapinfo = (lines) => `gameinfo\n{\n${[PLAYERS, ...lines].map((l) => `  ${l}\n`).join("")}}\n`
  + 'map MAP01 "One" { next = "MAP02" nointermission }\nmap MAP02 "Two" { next = "MAP01" nointermission }\n';

export function buildMap() {
  const m = new UdmfMap();
  m.room(0, 0, 1024, 512, ROOM, () => ({ side: { texturemiddle: "STARTAN2" } }));
  for (let i = 0; i < 4; i++) m.thing({ x: 64 + 64 * i, y: 64, angle: 90, type: i + 1 });
  for (const [cls, id, x, y] of [["ZXEventPost", TID.POST, 128, 384], ["ZXEventPost", TID.SECOND, 256, 384], ["ZXEventPost", TID.KILLED, 384, 384],
    ["ZXEventHand", TID.SHOOTER, 640, 256], ["ZXEventPost", TID.SHOT, 896, 256], ["ZXEventHand", TID.OTHER, 640, 448]]) m.thing({ x, y, angle: 0, type: ED[cls], id });
  return m;
}

const fixture = (name) => fs.readFileSync(fileURLToPath(new URL(`../fixtures/eventscripts/${name}.o`, import.meta.url)));
export function buildEventsPk3(lines = []) {
  return pk3([...["MAP01", "MAP02"].map((name) => ({ name: `maps/${name}.wad`, data: wad(mapLumps(name, buildMap())) })),
    { name: "decorate.txt", data: DECORATE }, { name: "mapinfo.txt", data: mapinfo(lines) },
    ...["evtone", "evttwo"].map((name) => ({ name: `acs/${name}.o`, data: fixture(name) })), { name: "LOADACS.txt", data: "evtone\nevttwo\n" }]);
}

// [Doruk-Aksoy] The fixture's lines in some text, without their zx, and without the class a clientside script saw.
export const linesOf = (text) => [...String(text).matchAll(/^zx(.*?)\s*$/gm)].map((m) => m[1].replace(/ class .*$/, ""));
// [Doruk-Aksoy] What an event logs: each of `names` in order with the type, its first argument and the activator's TID.
export const event = (type, first, tid, names = ORDER) => names.map((n) => `${n === "cs" ? "cs" : `ev ${n}`} ${type} ${first} ${tid}`);
export const pointers = (tag, name, [target, source, inflictor]) => `ptr ${tag} ${name} ${target} ${source} ${inflictor}`;
export function sameLines(what, got, want) {
  return JSON.stringify(got) === JSON.stringify(want) ? [] : [`${what}: logged [${got.join(" | ")}], not [${want.join(" | ")}]`];
}

// [Doruk-Aksoy] A console command and the fixture's lines in the tics after it.
export async function run(c, command, tics = 3) {
  const heard = cap.listen(c);
  try {
    await cap.exec(c, command, { quietMs: 60 });
    await cap.waitTics(c, tics);
    await cap.sleep(60);
    return linesOf(heard.text());
  } finally { heard.off(); }
}
const mode = (c, m, delay = 0) => run(c, `puke 1 ${m} ${delay}`, 1);
const hit = (c, target, by, damage) => run(c, `puke 2 ${target} ${by} ${damage}`);
const stateOf = async (c, tid) => (await run(c, `puke 5 ${tid}`, 1))[0];

// [Doruk-Aksoy] What a level's start logs: these scripts wait for the first tic, which runs the last one started first.
export const START = ["open two", "open one42", "open onenamed", "enter two", "enter one41", "enter onenamed"];
const starts = (text) => linesOf(text).filter((l) => /^(open|enter) /.test(l));

// [Doruk-Aksoy] How far a trace's SpawnActor stream moved from the first tic listing it to the last, its index starting over at 20 (SFMT::N32); null when no tic does.
const SPAWN_STREAM = "99367074", STREAM_LENGTH = 20;
export function spawnDraws(text) {
  const at = [...parseSimTrace(text).moves.values()].flat().map((w) => w.split(":")).filter(([crc]) => crc === SPAWN_STREAM).map(([, index]) => Number(index));
  return at.length ? (at[at.length - 1] - at[0] + STREAM_LENGTH) % STREAM_LENGTH : null;
}

// [Doruk-Aksoy] Three hits draw once for each of their two events, handled or not, as demos recorded with a MapSpot for every event need.
async function judgeDraws(c, dir, name) {
  const file = slashed(path.join(dir, `${name}.trace`));
  const done = c.waitEvent("trace", 30000);
  await c.rpc("sim.trace", { tics: 35, path: file });
  await cap.waitTics(c, 3);
  for (let i = 0; i < 3; i++) await hit(c, TID.SECOND, TID.OTHER, 1);
  await done;
  const drawn = spawnDraws(fs.readFileSync(file, "utf8"));
  return drawn === 6 ? [] : [`three hits drew ${drawn} times from the SpawnActor stream, not 6`];
}

const both = (first, tid, names = ORDER, armored = first) => [...event(EVENT.PREMOD, first, tid, names), ...event(EVENT.DAMAGED, armored, tid, names)];
// [Doruk-Aksoy] Hits that only log, armor between the two events, a spawn, a kill, and an event script started by hand, which reads its activator's own pointers.
export async function judgeOrder(c, dir) {
  await mode(c, MODE.LOG);
  const faults = await judgeDraws(c, dir, "order");
  faults.push(...sameLines("a hit", await hit(c, TID.POST, TID.OTHER, 40), [...both(40, TID.POST), "dealt 40"]));
  await run(c, `puke 4 ${TID.POST}`, 1);
  faults.push(...sameLines("a hit on armor", await hit(c, TID.POST, TID.OTHER, 90), [...both(90, TID.POST, ORDER, 60), "dealt 60"]));
  faults.push(...sameLines("the armored post", [await stateOf(c, TID.POST)], ["state 900 70"]));
  faults.push(...sameLines("a spawn", await run(c, "puke 7"), event(EVENT.SPAWNED, 0, TID.SPAWNED)));
  faults.push(...sameLines("a kill", await hit(c, TID.KILLED, TID.OTHER, 1000), [...both(1000, TID.KILLED), `kill one ${TID.KILLED}`, `kill two ${TID.KILLED}`, "dealt 1000"]));
  return faults;
}

// [Doruk-Aksoy] Three different actors of a hit, read at once and two seconds later, then the pointers of nested, removed and morphed targets.
export async function judgePointers(c) {
  const faults = [];
  await mode(c, MODE.POINTERS, 20);
  const shot = [TID.SHOT, TID.SHOOTER, TID.MISSILE];
  const all = (tag) => pointers(tag, "onenamed", shot);
  const [one, ...rest] = ORDER;
  const now = (type) => [...event(type, 9, TID.SHOT, [one]), all("now"), ...event(type, 9, TID.SHOT, rest)];
  // [Doruk-Aksoy] The missile is gone by the second reading, its state being done.
  const later = pointers("later", "onenamed", [TID.SHOT, TID.SHOOTER, -1]);
  faults.push(...sameLines("a missile's hit", await run(c, "puke 3", 45), [...now(EVENT.PREMOD), ...now(EVENT.DAMAGED), later, later]));

  const outer = [TID.POST, TID.OTHER, TID.OTHER], inner = [TID.SECOND, TID.OTHER, TID.OTHER];
  const read = (type, first, [tid, ...others], names) => names.flatMap((n) => [...event(type, first, tid, [n]), ...(n === one || n === "cs" ? [] : [pointers("after", n, [tid, ...others])])]);
  await mode(c, MODE.NESTED);
  faults.push(...sameLines("a hit within a hit's event", await hit(c, TID.POST, TID.OTHER, 40), [...read(EVENT.PREMOD, 40, outer, ORDER), ...read(EVENT.DAMAGED, 40, outer, [one]),
    ...read(EVENT.PREMOD, 7, inner, ORDER), ...read(EVENT.DAMAGED, 7, inner, ORDER), ...read(EVENT.DAMAGED, 40, outer, rest), "dealt 40"]));

  await mode(c, MODE.POINTERS, 1);
  faults.push(...sameLines("an event script started by hand", (await run(c, `puke 6 ${TID.SHOT} ${EVENT.DAMAGED}`, 5)), [...event(EVENT.DAMAGED, 5, 0, [one]), pointers("now", one, [-1, -1, -1]), pointers("later", one, [-1, -1, -1])]));

  await mode(c, MODE.REMOVE);
  const gone = [-1, TID.OTHER, TID.OTHER];
  const removed = (type, names) => names.flatMap((n) => [`${n === "cs" ? "cs" : `ev ${n}`} ${type} 40 0`, ...(n === "cs" ? [] : [pointers("after", n, gone)])]);
  faults.push(...sameLines("a target its handler removes", (await hit(c, TID.POST, TID.OTHER, 40)).filter((l) => !l.startsWith("dealt")),
    [...read(EVENT.PREMOD, 40, outer, ORDER), ...read(EVENT.DAMAGED, 40, outer, [one]), ...removed(EVENT.DAMAGED, rest)]));

  await run(c, `puke 8 ${TID.PLAYER}`, 1);
  await mode(c, MODE.MORPH);
  const player = [TID.PLAYER, TID.OTHER, TID.OTHER];
  faults.push(...sameLines("a player its handler morphs", (await hit(c, TID.PLAYER, TID.OTHER, 10)).filter((l) => !l.startsWith("dealt")),
    [...read(EVENT.PREMOD, 10, player, ORDER), ...read(EVENT.DAMAGED, 10, player, ORDER)]));
  return faults;
}

// [Doruk-Aksoy] A handler's result: half the damage and none, for a post and for a player, both in green armor.
export async function judgeResults(c) {
  const faults = [];
  await run(c, `puke 8 ${TID.PLAYER}`, 1);
  for (const [tid, full] of [[TID.POST, 1000], [TID.PLAYER, 100]]) {
    await run(c, `puke 4 ${tid}`, 1);
    await mode(c, MODE.HALF);
    // [Doruk-Aksoy] Green armor takes 10 of 30, and the handler half of the 20 left.
    await hit(c, tid, TID.OTHER, 30);
    faults.push(...sameLines(`${tid} after a halved hit`, [await stateOf(c, tid)], [`state ${full - 10} 90`]));
    await mode(c, MODE.ZERO);
    const none = await hit(c, tid, TID.OTHER, 30);
    faults.push(...sameLines(`${tid}'s cancelled hit`, none.slice(-1), ["dealt -1"]), ...sameLines(`${tid} after a cancelled hit`, [await stateOf(c, tid)], [`state ${full - 10} 80`]));
  }
  return faults;
}

// [Doruk-Aksoy] Lists for two scripts beside two without one, on both maps and again after a restart with files that list nothing.
const hears = { [EVENT.PREMOD]: ["twonamed", "two50", "cs"], [EVENT.DAMAGED]: ["onenamed", "twonamed", "two50", "cs"], [EVENT.SPAWNED]: ["one40", "twonamed", "two50", "cs"] };
export async function judgeListed(c, _dir, plain) {
  const faults = [];
  const round = async (what, names) => {
    await mode(c, MODE.LOG);
    faults.push(...sameLines(`${what}, a hit`, await hit(c, TID.POST, TID.OTHER, 40), [...event(EVENT.PREMOD, 40, TID.POST, names(EVENT.PREMOD)), ...event(EVENT.DAMAGED, 40, TID.POST, names(EVENT.DAMAGED)), "dealt 40"]));
    faults.push(...sameLines(`${what}, a spawn`, await run(c, "puke 7"), event(EVENT.SPAWNED, 0, TID.SPAWNED, names(EVENT.SPAWNED))));
  };
  await round("with lists", (type) => hears[type]);
  await mode(c, MODE.POINTERS, 1);
  faults.push(...sameLines("a listed script started by hand for another event", (await run(c, `puke 6 ${TID.SHOT} ${EVENT.PREMOD}`, 5)).slice(0, 1), event(EVENT.PREMOD, 5, 0, ["onenamed"])));
  for (const map of ["MAP02", "MAP01"]) {
    const heard = cap.listen(c);
    await cap.exec(c, `changemap ${map}`, cap.SLOW_COMMAND);
    await cap.waitInLevel(c);
    await cap.waitTics(c, 5);
    heard.off();
    faults.push(...sameLines(`${map}'s start`, starts(heard.text()), START));
    await round(`on ${map} again`, (type) => hears[type]);
  }
  await cap.exec(c, `wad_reload - ${slashed(plain)} map=MAP01`, { quietMs: 600 });
  await cap.waitInLevel(c, 60000);
  await cap.waitTics(c, 5);
  await round("after a restart without lists", () => ORDER);
  return faults;
}

// [Doruk-Aksoy] Nothing handling the event before armor: health and armor come out as with scripts that ignore it.
export async function judgeUnhandled(c, dir) {
  const faults = await judgeDraws(c, dir, "unhandled");
  await run(c, `puke 4 ${TID.POST}`, 1);
  faults.push(...sameLines("a hit without a script before armor", await hit(c, TID.POST, TID.OTHER, 90), [...event(EVENT.DAMAGED, 60, TID.POST), "dealt 60"]));
  faults.push(...sameLines("the armored post", [await stateOf(c, TID.POST)], ["state 940 70"]), ...sameLines("a spawn no script handles", await run(c, "puke 7"), []));
  return faults;
}

// [Doruk-Aksoy] A handler waiting as the game is saved goes on after the load, though a save does not hold its three actors.
export async function judgeSave(c, dir) {
  const file = slashed(path.join(dir, "waiting.zds"));
  await mode(c, MODE.POINTERS, 105);
  await hit(c, TID.POST, TID.OTHER, 40);
  await cap.exec(c, `save "${file}"`, { quietMs: 100 });
  await waitForFile(file, 30000);
  await cap.waitTics(c, 110);
  const heard = cap.listen(c);
  await cap.exec(c, `load "${file}"`, cap.SLOW_COMMAND);
  await cap.waitInLevel(c);
  await cap.waitTics(c, 110);
  heard.off();
  const waited = linesOf(heard.text()).filter((l) => l.startsWith("ptr later"));
  return [...(waited.length === 2 ? [] : [`${waited.length} waiting handlers went on after the load, not 2`]),
    ...sameLines("a hit after the load", (await hit(c, TID.SECOND, TID.OTHER, 5)).filter((l) => l.startsWith("ev")).slice(0, 1), event(EVENT.PREMOD, 5, TID.SECOND, ["onenamed"]))];
}

// [Doruk-Aksoy] The launches, which --config picks from, and what each says when it passes.
export const RUNS = [
  { name: "order", judge: judgeOrder, passed: "a level's start, hits, a spawn and a kill started every library's scripts in order, and each event drew once", starts: true },
  { name: "pointers", judge: judgePointers, passed: "every event script read its own event's three actors, delayed, nested, by hand, and with its target removed or morphed" },
  { name: "results", judge: judgeResults, passed: "a handler halved and cancelled damage behind armor, for a monster and a player" },
  { name: "save", judge: judgeSave, passed: "the waiting handlers went on over a save and load, and hits started the scripts as before" },
  { name: "listed", judge: judgeListed, lines: LISTED, passed: "listed scripts started for their events alone, others for all, over map changes, and a restart without lists forgot them", warns: /unknown event "GAMEEVENT_NO_SUCH"/ },
  { name: "unhandled", judge: judgeUnhandled, lines: NO_PREMOD, passed: "an event no script handles left damage and armor as they were" },
];

// [Doruk-Aksoy] Two engines at a time, each launch on its own PASS or FAIL line in RUNS' order.
export async function compareEventScripts({ port = 7798, engine, configs = RUNS } = {}, deps = {}) {
  const { launch = launchInstance, stop = stopInstance, connect = attach, readLog = readEngineLog } = deps;
  const dir = tempDir("fua-eventscripts-");
  const plain = path.join(dir, "events-plain.pk3");
  fs.writeFileSync(plain, buildEventsPk3());
  const results = new Map();
  const one = async (r, at) => {
    const file = r.lines ? path.join(dir, `events-${r.name}.pk3`) : plain;
    if (r.lines) fs.writeFileSync(file, buildEventsPk3(r.lines));
    let c = null, inst = null, faults;
    try {
      inst = await launch({ engine, port: at, iwad: FREEDOOM2, map: "MAP01", extraArgs: ["-file", file], cvars: { ...MUTE, sv_nomonsters: 0, fua_render_in_background: 1 } });
      c = await connect(inst);
      await cap.waitInLevel(c);
      await cap.waitTics(c, 5);
      const log = readLog(inst);
      faults = [...(r.starts ? sameLines("the level's start", starts(log), START) : []), ...(r.warns && !r.warns.test(log) ? [`the log does not say ${r.warns}`] : []), ...await r.judge(c, dir, plain)];
    } catch (e) { faults = [e.message]; } finally { if (c) c.close(); if (inst) await stop(inst); }
    results.set(r.name, faults.length ? `FAIL ${r.name}: ${faults.join("; ")}` : `PASS ${r.name}: ${r.passed}`);
  };
  const waiting = [...configs];
  const lane = async (at) => { for (let r = waiting.shift(); r; r = waiting.shift()) await one(r, at); };
  await Promise.all([lane(port), lane(port + 1)]);
  const lines = configs.map((r) => results.get(r.name));
  return { lines, failed: lines.filter((l) => l.startsWith("FAIL")).length };
}
compareEventScripts.judgedAlone = true;

runScenarioIfMain(import.meta.url, () => ({ name: "eventscripts", configs: RUNS }), compareEventScripts);
