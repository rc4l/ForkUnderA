// [Doruk-Aksoy] +CLIENTSIDE (features/decorate-uzdoom): UZDoom's client-side actors, which the world never holds; exit 0 when offline, as in UZDoom, the world
// [Doruk-Aksoy] counts none by class or TID, nothing bumps into one, A_RemoveChildren leaves a client-side child, a client-side replacement is refused, an item
// [Doruk-Aksoy] keeps being one and a save keeps none, and in a netgame the server holds none while every client holds its own copy and the player walks through.
//
// usage:  node scenarios/decorateclientside.mjs [--uzdoom]   (--uzdoom runs the offline checks in a UZDoom build, judged by its log)
import fs from "node:fs";
import os from "node:os";
import path from "node:path";
import { UdmfMap, wad, mapLumps, pk3 } from "../src/udmf.mjs";
import { acsScripts, callFunc, ACSF, PCD } from "../src/acs.mjs";
import { runScenarioIfMain, compareOfflineAndOnline, isMain, MUTE } from "../src/template.mjs";
import { runUzdoom } from "../src/uzdoom.mjs";
import * as cap from "../src/capture.mjs";
import { addPlayerStarts, result } from "../src/netacs.mjs";
import { SNAP_SERVER_CVARS, LEGACY_SERVER_CVARS } from "../src/netplay.mjs";

// [Doruk-Aksoy] Where the player starts and the client-side wall it walks through, and the y past the wall a walk must reach.
export const START = { x: 512, y: 128 }, CS_WALL = { x: 512, y: 384 }, WORLD_WALL = { x: 256, y: 640 }, PAST_WALL = 440;
export const CS_SPOT = { x: 768, y: 256 }, SPOT_TID = 1, CS_TID = 77;
export const NUM = { mark: 20400, wall: 20401, worldWall: 20402, parent: 20405, flagged: 20406 };
export const CS_CLASSES = ["ZxCsMark", "ZxCsWall", "ZxCsKid", "ZxCsFlagged"];

const actor = (head, props, states) => [`actor ${head}`, "{", ...props.map((p) => `\t${p}`), "\tStates", "\t{", ...states.map((s) => (s.endsWith(":") ? `\t${s}` : `\t\t${s}`)), "\t}", "}"];
const logState = (text) => `TNT1 A 0 A_Log("${text}")`;
const wall = (head, extra) => actor(head, [...extra, "+SOLID", "+NOGRAVITY", "Radius 32", "Height 128"], ["Spawn:", "BAL1 A -1", "Stop"]);

export const DECORATE = [
  ...actor(`ZxCsMark ${NUM.mark}`, ["+CLIENTSIDE", "+NOGRAVITY", "Radius 8", "Height 16"], ["Spawn:", "BAL1 A -1", "Stop"]),
  ...wall(`ZxCsWall ${NUM.wall}`, ["+CLIENTSIDE"]),
  ...wall(`ZxWorldWall ${NUM.worldWall}`, []),
  // [Doruk-Aksoy] A world parent removes its children a tic after spawning a client-side one, which the world's list never held.
  ...actor("ZxCsKid", ["+CLIENTSIDE", "+NOGRAVITY", "+NOINTERACTION"], ["Spawn:", "TNT1 A 10", logState("zxcheck kid pass"), "TNT1 A -1", "Stop"]),
  ...actor(`ZxCsParent ${NUM.parent}`, ["+NOGRAVITY", "+NOINTERACTION"],
    ["Spawn:", "TNT1 A 2", 'TNT1 A 0 A_SpawnItemEx("ZxCsKid", 0, 0, 0, 0, 0, 0, 0, SXF_NOCHECKPOSITION|SXF_SETMASTER)', "TNT1 A 1 A_RemoveChildren(true, RMVF_EVERYTHING)", "TNT1 A -1", "Stop"]),
  ...actor(`ZxCsFlagged ${NUM.flagged}`, ["+CLIENTSIDE", "+NOGRAVITY", "+NOINTERACTION"],
    ["Spawn:", "TNT1 A 2", 'TNT1 A 0 A_CheckFlag("CLIENTSIDE", "Yes")', logState("zxcheck flag fail"), "Stop", "Yes:", logState("zxcheck flag pass"), "TNT1 A -1", "Stop"]),
  // [Doruk-Aksoy] A world class and the client-side class that tries to replace it, which UZDoom refuses.
  ...actor("ZxWorldThing", ["+NOGRAVITY", "+NOINTERACTION"], ["Spawn:", "TNT1 A -1", "Stop"]),
  ...actor("ZxCsReplacer replaces ZxWorldThing", ["+CLIENTSIDE", "+NOGRAVITY", "+NOINTERACTION"], ["Spawn:", "TNT1 A -1", "Stop"]),
  ...actor("ZxCsItem : Inventory", ["+CLIENTSIDE", "Inventory.MaxAmount 5"], ["Spawn:", "BON1 A -1", "Stop"]),
].join("\n") + "\n";

export function buildMap() {
  const m = new UdmfMap();
  m.room(0, 0, 1024, 1024, { heightfloor: 0, heightceiling: 256, texturefloor: "FLOOR4_8", textureceiling: "CEIL3_5", lightlevel: 192 },
    () => ({ side: { texturemiddle: "STARTAN2" } }));
  m.thing({ x: START.x, y: START.y, angle: 90, type: 1 });
  addPlayerStarts(m, [[384, 128], [640, 128]]);
  m.thing({ x: CS_WALL.x, y: CS_WALL.y, type: NUM.wall });
  m.thing({ x: WORLD_WALL.x, y: WORLD_WALL.y, type: NUM.worldWall });
  m.thing({ x: 768, y: 640, type: NUM.mark });
  m.thing({ x: 832, y: 640, type: NUM.parent });
  m.thing({ x: 896, y: 640, type: NUM.flagged });
  m.thing({ x: CS_SPOT.x, y: CS_SPOT.y, type: 9001, id: SPOT_TID });
  return m;
}

// [Doruk-Aksoy] The strings the scripts use, indexed from 0.
export const STRINGS = ["ZxCsMark", "ZxWorldThing", "ZxCsReplacer", "ZxCsItem", "zxval count ", "zxval tid ", "zxval spawned ", "zxval replaced ", "zxval replacer ",
  "zxval walk ", "zxval item "];
const S = Object.fromEntries(STRINGS.map((s, i) => [s.trim().replace(/^zxval /, ""), i]));
const logValue = (label, value) => [PCD.BEGINPRINT, PCD.PUSHNUMBER, S[label], PCD.PRINTSTRING, ...value, PCD.PRINTNUMBER, PCD.ENDLOG];
const countName = (cls) => [PCD.PUSHNUMBER, S[cls], PCD.PUSHNUMBER, 0, PCD.THINGCOUNTNAME];

// [Doruk-Aksoy] Script 1 (open) counts the map's client-side mark by class, spawns one with a TID and counts that TID, then spawns the replaced world class;
// [Doruk-Aksoy] script 2 (puked by the player after its walk) logs where the walk ended and how many client-side items the player holds.
export const behavior = () => acsScripts([
  { number: 1, open: true, code: [PCD.PUSHNUMBER, 10, PCD.DELAY,
    ...logValue("count", countName("ZxCsMark")),
    ...logValue("spawned", callFunc(ACSF.SpawnSpotForced, [[PCD.PUSHNUMBER, S.ZxCsMark], SPOT_TID, CS_TID, 0])),
    ...logValue("tid", [PCD.PUSHNUMBER, 0, PCD.PUSHNUMBER, CS_TID, PCD.THINGCOUNT]),
    ...callFunc(ACSF.SpawnSpotForced, [[PCD.PUSHNUMBER, S.ZxWorldThing], SPOT_TID, 0, 0]), PCD.DROP,
    ...logValue("replaced", countName("ZxWorldThing")), ...logValue("replacer", countName("ZxCsReplacer")), PCD.TERMINATE] },
  { number: 2, open: false, code: [...logValue("walk", [PCD.PUSHNUMBER, 0, PCD.GETACTORY, PCD.PUSHNUMBER, 65536, PCD.DIVIDE]),
    ...logValue("item", [PCD.PUSHNUMBER, S.ZxCsItem, PCD.CHECKINVENTORY]), PCD.TERMINATE] },
], STRINGS);

export const buildPk3 = () => pk3([
  { name: "maps/MAP01.wad", data: wad(mapLumps("MAP01", buildMap(), { behavior: behavior() })) },
  { name: "decorate.txt", data: DECORATE },
]);

// [Doruk-Aksoy] The checks a log must show: each logged pass, the control never, and each value as UZDoom gives it.
export const WANT = { count: 0, spawned: 1, tid: 0, replaced: 1, replacer: 0 };
export function judgeLog(log, { walked = true } = {}) {
  const text = String(log);
  const faults = [];
  const passed = new Set([...text.matchAll(/zxcheck (\w+) pass/g)].map((m) => m[1]));
  for (const id of ["kid", "flag"]) if (!passed.has(id)) faults.push(`${id} logged no pass`);
  if (/zxcheck flag fail/.test(text)) faults.push("A_CheckFlag found no CLIENTSIDE");
  const values = new Map([...text.matchAll(/zxval (\w+) (-?\d+)/g)].map((m) => [m[1], Number(m[2])]));
  for (const [k, want] of Object.entries(WANT)) if (values.get(k) !== want) faults.push(`${k} ${values.get(k) ?? "not logged"}, not ${want}`);
  if (walked) {
    if (!(values.get("walk") > PAST_WALL)) faults.push(`the walk stopped at y ${values.get("walk") ?? "?"}, short of ${PAST_WALL}`);
    if (values.get("item") !== WANT_ITEM) faults.push(`the player holds ${values.get("item") ?? "?"} client-side items, not ${WANT_ITEM}`);
  }
  return faults;
}
export let WANT_ITEM = 1;

// [Doruk-Aksoy] The walk and the puke, typed in either engine.
export const WALK = ["give ZxCsItem", "cl_run 0", "+forward"], WALK_TICS = 70, AFTER_WALK = ["-forward", "puke 2"];

// [Doruk-Aksoy] UZDoom: the open script's checks, the walk, then script 2.
export const uzdoomChain = () => ["wait 20", ...WALK, `wait ${WALK_TICS}`, ...AFTER_WALK, "wait 10", "quit"].join(";");
export function runInUzdoom({ dir = fs.mkdtempSync(path.join(os.tmpdir(), "decorateclientside-uz-")), run = runUzdoom } = {}) {
  const file = path.join(dir, "decorateclientside-uz.pk3");
  fs.writeFileSync(file, buildPk3());
  const log = run({ pk3: file, map: "MAP01", chain: uzdoomChain(), dir: path.join(dir, "run"), timeoutMs: 60000 });
  fs.writeFileSync(path.join(dir, "uzdoom-log.txt"), String(log));
  return result("uzdoom", judgeLog(log), "UZDoom's world holds no client-side actor, and the player walks through one");
}

const readLog = (f) => (f && fs.existsSync(f) ? fs.readFileSync(f, "utf8") : "");
const rows = async (c) => (await c.rpc("world.actors", { limit: 100000, all: true }))?.actors || [];
const csRows = (list) => list.filter((a) => CS_CLASSES.includes(a.c));

async function walk(c) {
  await cap.waitTics(c, 20);
  for (const cmd of WALK) await cap.exec(c, cmd, { quietMs: 60 });
  await cap.waitTics(c, WALK_TICS);
  for (const cmd of AFTER_WALK) await cap.exec(c, cmd, { quietMs: 200 });
  await cap.waitTics(c, 5);
}

// [Doruk-Aksoy] A save and its load: the world things come back, the client-side ones do not.
async function saveFaults(c, inst) {
  const file = path.join(os.tmpdir(), `decorateclientside-${inst.port || process.pid}.zds`).replace(/\\/g, "/");
  const before = csRows(await rows(c));
  await cap.exec(c, `save "${file}"`, { quietMs: 600 });
  await cap.exec(c, `load "${file}"`, { quietMs: 600 });
  await cap.waitInLevel(c);
  await cap.waitTics(c, 5);
  const after = await rows(c);
  fs.rmSync(file, { force: true });
  const faults = [];
  if (!before.length) faults.push("no client-side actor stood before the save");
  if (csRows(after).length) faults.push(`the load brought back ${csRows(after).map((a) => a.c).join(", ")}`);
  if (!after.some((a) => a.c === "ZxWorldWall")) faults.push("the world wall did not come back from the save");
  return faults;
}

export async function judgeLaunch(c, inst, label) {
  await walk(c);
  const faults = judgeLog(readLog(inst.log) + "\n" + readLog(inst.stdioLog));
  faults.push(...(await saveFaults(c, inst)));
  return result(label, faults, "the world holds no client-side actor, the player walks through one and a save keeps none");
}

// [Doruk-Aksoy] What is wrong with one machine's client-side actors: the server must list none, a client each of the map's.
export function netFaults(who, list, { server }) {
  const held = csRows(list).map((a) => a.c);
  if (server) return held.length ? [`${who} holds ${held.join(", ")}`] : [];
  return ["ZxCsMark", "ZxCsWall", "ZxCsFlagged"].filter((cls) => !held.includes(cls)).map((cls) => `${who} holds no ${cls}`);
}

export async function judgeNetplay(set, label) {
  const sc = set.server.c;
  const player = set.clients.find((m) => m.role === "player");
  await cap.waitTics(sc, 20);
  const faults = [];
  faults.push(...netFaults("the server", await rows(sc), { server: true }));
  for (const m of set.clients) faults.push(...netFaults(`the ${m.role}`, await rows(m.c), { server: false }));
  await walk(player.c);
  for (const m of set.clients) await cap.waitTics(m.c, 10);
  const body = (list) => list.find((a) => a.player === 0 && /Player/.test(a.c));
  for (const [who, c] of [["the server", sc], ...set.clients.map((m) => [`the ${m.role}`, m.c])]) {
    const b = body(await rows(c));
    if (!b || !(b.y > PAST_WALL)) faults.push(`${who} holds the player at y ${b?.y ?? "?"}, short of ${PAST_WALL}`);
  }
  return result(label, faults, "the server holds no client-side actor, every client its own, and the player walks through the client-side wall everywhere");
}

export const SIDES = [{ name: "vk", launchCvars: { ...MUTE } }];
export const CONFIGS = [{ name: "legacy", players: 1, observers: 1, serverCvars: LEGACY_SERVER_CVARS }, { name: "snap", players: 1, observers: 1, serverCvars: SNAP_SERVER_CVARS }];

if (process.argv.includes("--uzdoom") && isMain(import.meta.url)) {
  const r = runInUzdoom();
  console.log(r.line);
  process.exit(r.failed ? 1 : 0);
} else {
  runScenarioIfMain(import.meta.url, () => ({ name: "decorateclientside", wad: buildPk3(), maps: ["MAP01"], sides: SIDES, configs: CONFIGS, judgeLaunch, judgeNetplay }),
    compareOfflineAndOnline);
}
