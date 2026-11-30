// [Kaori-Chani] Phase 6 step 1's fail-first: exit 0 when a client's scripts find the server's
// barrels by the net ids it hands out, count and trace them, and its shots agree, no TID read.
//
// usage:  node scenarios/netmirrorworld.mjs
import { UdmfMap, wad, mapLumps, pk3 } from "../src/udmf.mjs";
import { acsScripts, callFunc, ACSF, PCD, SCRIPT, SCRIPTF } from "../src/acs.mjs";
import { SPECIAL, THING } from "../src/doomnums.mjs";
import { runScenarioIfMain, compareNetplay } from "../src/template.mjs";
import { addClient, SNAP_SERVER_CVARS } from "../src/netplay.mjs";
import { withNetCopies, addPlayerStarts, runSteps, who, result } from "../src/netacs.mjs";
import { parseConsoleJson } from "../src/telemetry.mjs";
import { matchShots } from "./farhitscan.mjs";
import * as cap from "../src/capture.mjs";

const ROOM = { heightfloor: 0, heightceiling: 256, texturefloor: "FLOOR4_8",
  textureceiling: "CEIL3_5", lightlevel: 192 };
export const STRINGS = ["mwa", "mwb", "mwc", "mwd", "mwe1", "mwe2", " ", "ExplosiveBarrel"];
const S = Object.fromEntries(STRINGS.map((s, i) => [s, i]));
// [Kaori-Chani] fua_ handles, queries and traces (acshandles, acsqueries, acstraces).
const FN = { GetActorHandle: 24020, HandleValid: 24021, QueryCreate: 24040, QueryClear: 24042,
  QueryFilter: 24043, FindActors: 24045, FindActorsOfClass: 24046, TracerCreate: 24050,
  LineTrace: 24055 };
const SET_ACTIVATOR = 12, FQ_CLASS = 1, TRF_ABSPOSITION = 1, HIT_ACTOR = 4;
const fx = (n) => Math.round(n * 65536);
const fn = (name, ...args) => callFunc(FN[name], args);
const num = (n) => [PCD.PUSHNUMBER, n];
const sv = (n) => [PCD.PUSHSCRIPTVAR, n];
const setSv = (n, words) => [...words, PCD.ASSIGNSCRIPTVAR, n];
const kept = [PCD.PUSHGLOBALVAR, 1];
const netOf = (tid) => callFunc(ACSF.GetNetID, [tid, 0]);
const activator = (tid) => [...callFunc(SET_ACTIVATOR, [tid]), PCD.DROP];
const isBarrel = callFunc(ACSF.CheckActorClass, [0, S.ExplosiveBarrel]);
const executeAlways = (script, a1, a2) => [...num(script), ...num(0), ...a1, ...a2, ...num(0),
  PCD.LSPEC1 + 4, SPECIAL.ACS_ExecuteAlways];
const value = (v) => [PCD.PUSHNUMBER, S[" "], PCD.PRINTSTRING, ...v, PCD.PRINTNUMBER];
const logWords = (tag, values) => [PCD.BEGINPRINT, PCD.PUSHNUMBER, S[tag], PCD.PRINTSTRING,
  ...values.flatMap(value), PCD.ENDLOG];
const logScript = (tag, values, before = []) => [...before, ...logWords(tag, values),
  PCD.TERMINATE];

// [Kaori-Chani] Tids only the server's scripts read: A, C and D's barrels, E's, and B's spawn.
export const TID = { a: 11, b: 12, c: 13, removed: 14, spawned: 20 };
export const BARRELS = [[1000, 300, TID.a], [1000, 700, TID.b], [1100, 900, TID.c],
  [900, 600, TID.removed]];
export const ZOMBIES = [1628, 1700, 1772];
export const SHOOTER_Y = 512, SHOTS = 8;
const AREA = [1000, 600, 0, 450], LANE = { x: 600, y: 700, z: 16 };
// [Kaori-Chani] Ten seconds, since the shooter's client, busy with its shots, can print late.
const MORE = 350;
// [Kaori-Chani] Server scripts are puked on its console; C and D get copies at +1000 for START.
export const N = { A: 1, C: 3, D: 4, E_KEEP: 5, E_REMOVE: 6, E_READ: 7, B: 8,
  CL_A: 101, CL_E_KEEP: 105, CL_E_READ: 107, CL_B: 108 };

// [Kaori-Chani] Part A: each barrel the activator of a CLIENTSIDE script given its net id.
const serverA = () => [...[TID.a, TID.b, TID.c].flatMap((tid, i) => [...activator(tid),
  ...executeAlways(N.CL_A, netOf(tid), num(i))]), PCD.TERMINATE];
// [Kaori-Chani] Index, net id, the activator's class and net id, then by net id class and handle.
const clientA = () => logScript("mwa", [sv(1), sv(0), isBarrel, callFunc(ACSF.GetNetID, [0, 0]),
  callFunc(ACSF.SetActivatorByNetID, [sv(0)]), isBarrel,
  fn("HandleValid", fn("GetActorHandle", 0))]);
// [Kaori-Chani] Part C: ThingCountName, CheckProximity from the player, a class and an area query.
const areaQuery = () => [...fn("QueryClear", sv(0)), PCD.DROP,
  ...fn("QueryFilter", sv(0), FQ_CLASS, S.ExplosiveBarrel), PCD.DROP,
  ...fn("FindActors", sv(0), ...AREA.map(fx))];
const clientC = () => logScript("mwc", [
  [PCD.PUSHNUMBER, S.ExplosiveBarrel, PCD.PUSHNUMBER, 0, PCD.THINGCOUNTNAME],
  callFunc(ACSF.CheckProximity, [0, S.ExplosiveBarrel, fx(2000), BARRELS.length]),
  fn("FindActorsOfClass", sv(0), S.ExplosiveBarrel), areaQuery()], setSv(0, fn("QueryCreate")));
// [Kaori-Chani] Part D: fua_LineTrace east from a map point, along a lane with one barrel in it.
const clientD = () => logScript("mwd", [fn("LineTrace", sv(0), 0, 0, fx(2048), 0,
  TRF_ABSPOSITION, fx(LANE.z), fx(LANE.x), fx(LANE.y))], setSv(0, fn("TracerCreate")));
// [Kaori-Chani] Part E: a handle kept to the barrel the server then removes, read again after.
const serverEKeep = () => [...activator(TID.removed),
  ...executeAlways(N.CL_E_KEEP, netOf(TID.removed), num(0)), PCD.TERMINATE];
const clientEKeep = () => logScript("mwe1", [kept, fn("HandleValid", kept)],
  [...callFunc(ACSF.SetActivatorByNetID, [sv(0)]), PCD.DROP, ...fn("GetActorHandle", 0),
    PCD.ASSIGNGLOBALVAR, 1]);
const serverERemove = () => [...num(TID.removed), PCD.LSPEC1, SPECIAL.Thing_Remove,
  PCD.TERMINATE];
const serverERead = () => [...executeAlways(N.CL_E_READ, num(0), num(0)), PCD.TERMINATE];
const clientERead = () => logScript("mwe2", [fn("HandleValid", kept)]);
// [Kaori-Chani] Part B: a barrel spawned and made a CLIENTSIDE script's activator in one tic.
const spawnB = () => [...callFunc(ACSF.SpawnForced, [S.ExplosiveBarrel, fx(700), fx(300), 0,
  TID.spawned, 0]), PCD.DROP];
const serverB = () => [...spawnB(), ...activator(TID.spawned),
  ...executeAlways(N.CL_B, netOf(TID.spawned), num(0)), PCD.TERMINATE];
const clientB = () => logScript("mwb", [sv(0), isBarrel, callFunc(ACSF.GetNetID, [0, 0])]);

export function buildNetMirrorWorldPk3() {
  const m = new UdmfMap();
  m.room(0, 0, 2048, 1024, ROOM, () => ({ side: { texturemiddle: "STARTAN2" } }));
  m.thing({ x: 128, y: SHOOTER_Y, angle: 0, type: 1 });
  addPlayerStarts(m, [[128, 160], [128, 864], [64, 960]]);
  for (const [x, y, id] of BARRELS) m.thing({ x, y, angle: 0, type: THING.ExplosiveBarrel, id });
  for (const x of ZOMBIES)
    m.thing({ x, y: SHOOTER_Y, angle: 0, type: THING.Zombieman, ambush: true });
  const closed = (number, code, extra = {}) => ({ number, code, type: SCRIPT.CLOSED, ...extra });
  const clientside = (number, code) => closed(number, code, { flags: SCRIPTF.CLIENTSIDE, args: 2 });
  const scripts = withNetCopies([closed(N.A, serverA()), closed(N.C, clientC()),
    closed(N.D, clientD()), closed(N.E_KEEP, serverEKeep()), closed(N.E_REMOVE, serverERemove()),
    closed(N.E_READ, serverERead()), closed(N.B, serverB()), clientside(N.CL_A, clientA()),
    clientside(N.CL_E_KEEP, clientEKeep()), clientside(N.CL_E_READ, clientERead()),
    clientside(N.CL_B, clientB())], [N.C, N.D]);
  const behavior = acsScripts(scripts, STRINGS);
  return pk3([{ name: "maps/MAP01.wad", data: wad(mapLumps("MAP01", m, { behavior })) }]);
}

// [Kaori-Chani] Every "<tag> n n ..." line in a machine's output, as arrays of numbers.
export function rowsOf(text, tag) {
  const line = new RegExp(`^\\s*${tag}((?: -?\\d+)+)\\s*$`, "gm");
  return [...String(text).matchAll(line)].map((x) => x[1].trim().split(" ").map(Number));
}

// [Kaori-Chani] Part A's faults: each barrel its script's activator, then found by its net id.
export function judgeA(rows) {
  const faults = [];
  for (let i = 0; i < 3; i++) {
    const r = rows.find((x) => x[0] === i);
    if (!r) { faults.push(`A: barrel ${i} logged nothing`); continue; }
    const [, net, cls, gn, byId, cls2, hv] = r;
    if (cls !== 1 || gn !== net)
      faults.push(`A: barrel ${i}'s activator read class ${cls}, net id ${gn}`);
    if (byId !== 1 || cls2 !== 1 || hv !== 1)
      faults.push(`A: SetActivatorByNetID(${net}) gave ${byId}, class ${cls2}, handle ${hv}`);
  }
  return faults;
}

export function judgeC(rows, barrels) {
  const r = rows[0];
  if (!r) return ["C: logged nothing"];
  const [count, prox, ofClass, area] = r;
  if (count === barrels && prox === 1 && ofClass === barrels && area === barrels) return [];
  return [`C: ThingCountName ${count}, CheckProximity ${prox}, class query ${ofClass},`
    + ` area query ${area}, not ${barrels} 1 ${barrels} ${barrels}`];
}

export function judgeD(rows) {
  const hit = rows[0]?.[0];
  if (hit === HIT_ACTOR) return [];
  return [`D: the lane's trace hit type ${hit ?? "nothing"}, not an actor`];
}

export function judgeE(keep, read) {
  const k = keep[0], r = read[0];
  if (!k) return ["E: logged no handle"];
  if (!r) return ["E: logged nothing after the removal"];
  const faults = [];
  if (!(k[0] > 0 && k[1] === 1)) faults.push(`E: the handle by net id was ${k[0]}, valid ${k[1]}`);
  if (r[0] !== 0) faults.push(`E: after the server removed the barrel its handle read ${r[0]}`);
  return faults;
}

export function judgeB(rows) {
  const r = rows[0];
  if (!r) return ["B: logged nothing"];
  if (r[1] === 1 && r[2] === r[0]) return [];
  return [`B: the fresh barrel's activator read class ${r[1]}, net id ${r[2]}, not 1 and ${r[0]}`];
}

// [Kaori-Chani] The pistol's faults: every shot traced, and the shooter's trace hitting the monster
// on the server's hits, since a miss agrees by itself once the zombiemen are dead.
export function judgeShots(shots, bar) {
  const traced = shots.filter((s) => s.client !== null && s.client !== undefined);
  const hits = shots.filter((s) => s.server >= 0);
  const agreed = hits.filter((s) => s.client === s.server);
  const faults = [];
  if (shots.length < SHOTS - 2) faults.push(`D: the server counted ${shots.length} of ${SHOTS}`);
  if (!hits.length) faults.push("D: the server's shots hit no zombieman");
  const of = `of ${shots.length}`;
  if (traced.length < shots.length) faults.push(`D: the shooter traced ${traced.length} ${of}`);
  if (agreed.length < bar * hits.length)
    faults.push(`D: the shooter hit the same on ${agreed.length} of the server's ${hits.length}`);
  return faults;
}

// [Kaori-Chani] Each member's output after `command` on the server's console and `tics` more tics,
// and up to MORE beyond while a member has printed no `tag` line, as a busy client prints late.
async function heardAfter(set, members, command, tics, tag) {
  const heard = members.map((m) => [m, cap.listen(m.c)]);
  await cap.exec(set.server.c, command, { quietMs: 300 });
  await cap.waitTics(set.server.c, tics);
  const silent = () => heard.some(([, h]) => !rowsOf(h.text(), tag).length);
  for (let more = 0; more < MORE && silent(); more += 5) await cap.waitTics(set.server.c, 5);
  return new Map(heard.map(([m, h]) => { const t = h.text(); h.off(); return [m, t]; }));
}

const report = async (c) => {
  const j = parseConsoleJson(await cap.exec(c, "fua_unlagged_report", cap.SLOW_COMMAND));
  return j && Array.isArray(j.shots) ? j : { shots: [] };
};

async function fireShots(set, shooter) {
  await cap.exec(shooter.c, "god", { quietMs: 120 });
  for (const c of [set.server.c, shooter.c])
    await cap.exec(c, "fua_unlagged_report reset", { quietMs: 120 });
  for (let i = 0; i < SHOTS; i++) {
    await cap.exec(shooter.c, "+attack", { quietMs: 30 });
    await cap.sleep(60);
    await cap.exec(shooter.c, "-attack", { quietMs: 30 });
    await cap.sleep(600);
  }
  await cap.waitTics(set.server.c, 70);
  return matchShots(await report(set.server.c), await report(shooter.c));
}

const PASSED = "every client found the server's barrels by net id, counted and traced them, its"
  + " shots agreed, a removed barrel's handle went stale, and a fresh barrel was its activator";

export async function judgeNetplay(set, label, { config }) {
  const sc = set.server.c;
  const faults = [];
  const add = (m, list) => faults.push(...list.map((f) => `${who(m)}: ${f}`));
  const each = (heard, judge) => { for (const [m, t] of heard) add(m, judge(t)); };
  await cap.waitTics(sc, 70);
  const all = (command, tics, tag) => heardAfter(set, set.clients, command, tics, tag);
  each(await all(`puke ${N.A}`, 105, "mwa"), (t) => judgeA(rowsOf(t, "mwa")));
  const steps = [{ script: N.C, tags: ["c"], server: false, tics: 70 },
    { script: N.D, tags: ["d"], server: false, tics: 70 }];
  for (const [m, logs] of await runSteps(set, steps, { server: false }))
    add(m, [...judgeC(rowsOf(logs.c, "mwc"), BARRELS.length), ...judgeD(rowsOf(logs.d, "mwd"))]);
  add(set.clients[0], judgeShots(await fireShots(set, set.clients[0]), config.agree));
  const keep = await all(`puke ${N.E_KEEP}`, 70, "mwe1");
  await cap.exec(sc, `puke ${N.E_REMOVE}`, { quietMs: 300 });
  await cap.waitTics(sc, 105);
  const read = await all(`puke ${N.E_READ}`, 70, "mwe2");
  for (const m of set.clients)
    add(m, judgeE(rowsOf(keep.get(m), "mwe1"), rowsOf(read.get(m), "mwe2")));
  each(await all(`puke ${N.B}`, 105, "mwb"), (t) => judgeB(rowsOf(t, "mwb")));
  const late = await addClient(set, { role: "latejoin" });
  await cap.waitTics(sc, 70);
  each(await heardAfter(set, [late], `puke ${N.A}`, 105, "mwa"), (t) => judgeA(rowsOf(t, "mwa")));
  return result(label, faults, PASSED);
}

const SHOOTER = { cl_clientsidepuffs: 1 };
const AT = (level) => ({ ...SNAP_SERVER_CVARS, fua_snap_nolegacy: level });
const config = (name, level, extra) => ({ name, players: 1, observers: 1, level,
  serverCvars: AT(level), clientCvars: SHOOTER, agree: 0.9, ...extra });
// [Kaori-Chani] Level 3, where the barrels are mirrors, and level 2, where legacy copies hold ids.
export const CONFIGS = [config("level3-lan", 3),
  config("level3-ping100", 3, { lag: "100", agree: 0.75 }), config("level2-lan", 2)];

runScenarioIfMain(import.meta.url, () => ({ name: "netmirrorworld", wad: buildNetMirrorWorldPk3(),
  maps: ["MAP01"], configs: CONFIGS, judgeNetplay }), compareNetplay);
