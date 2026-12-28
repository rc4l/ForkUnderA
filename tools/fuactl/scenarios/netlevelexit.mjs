// [Doruk-Aksoy] The level exit event (features/level-exit) in a netgame at snapshot level 3: exit 0 when a held exit keeps every client in the level with its switch back up and no "exited the level", a second player's use fires it again,
// [Doruk-Aksoy] A_BrainDie's held exit leaves no client's level behind, the resume takes everyone to the map with one message, a player gone before it is not named, a late joiner changes map with the others, changemap, nextmap and the time limit
// [Doruk-Aksoy] work while one is held and forget it, and a survival restart forgets it too.
//
// usage:  node scenarios/netlevelexit.mjs
import fs from "node:fs";
import { fileURLToPath } from "node:url";
import { UdmfMap, wad, mapLumps, pk3 } from "../src/udmf.mjs";
import { runScenarioIfMain, compareNetplay } from "../src/template.mjs";
import { addClient, readEngineLog } from "../src/netplay.mjs";
import { arriveOn, onSnapshots, result, who } from "../src/netacs.mjs";
import { readWorld } from "../src/netdiff.mjs";
import * as cap from "../src/capture.mjs";
import { ANSWER, DECORATE, guideLibrary, KIND, logPrints, SOURCE, mapinfo, reports, reportFaults, resumes } from "./levelexit.mjs";

const ROOM = { heightfloor: 0, heightceiling: 128, texturefloor: "FLOOR4_8", textureceiling: "CEIL3_5", lightlevel: 192 };
const EXIT_NORMAL = 243, DEATHMATCH_START = 11;
export const BRAIN_TID = 50;
// [Doruk-Aksoy] Survival seconds before a round starts.
const COUNTDOWN = 3;
// [Doruk-Aksoy] Every player stands at the west wall, one one-time exit switch, near enough to use it.
const STARTS = [[40, 128], [40, 224], [40, 320], [40, 416]];

export function buildNetMap(exits) {
  const m = new UdmfMap();
  m.room(0, 0, 512, 512, ROOM, (edge) => (edge === "west" && exits
    ? { side: { texturemiddle: "SW1STRTN" }, line: { special: EXIT_NORMAL, arg0: 0, playeruse: true } } : { side: { texturemiddle: "STARTAN2" } }));
  STARTS.forEach(([x, y], i) => { m.thing({ x, y, angle: 180, type: i + 1 }); m.thing({ x, y, angle: 180, type: DEATHMATCH_START }); });
  if (exits) m.thing({ x: 400, y: 256, angle: 0, type: 20603, id: BRAIN_TID });
  return m;
}
// [Doruk-Aksoy] The exit switch's line and side in that map.
export const exitLine = (m) => m.lines.findIndex((l) => l.special === EXIT_NORMAL);

const fixture = () => ({ name: "lexit", data: fs.readFileSync(fileURLToPath(new URL("../fixtures/levelexit/lexit.o", import.meta.url))) });
export function buildNetLevelExitPk3(library = fixture()) {
  return pk3([
    ...["MAP01", "MAP02", "MAP03", "MAP04", "MAP05"].map((name) => ({ name: `maps/${name}.wad`, data: wad(mapLumps(name, buildNetMap(name === "MAP01"))) })),
    { name: "decorate.txt", data: DECORATE }, { name: "mapinfo.txt", data: mapinfo(true) },
    { name: `acs/${library.name}.o`, data: library.data }, { name: "LOADACS.txt", data: `${library.name}\n` },
  ]);
}

// [Doruk-Aksoy] The names "NAME exited the level." gave in a log.
export const exitMessages = (text) => [...String(text).matchAll(/^(.*) exited the level\./gm)].map((m) => m[1].trim());

const MAP = buildNetMap(true);
const LINE = exitLine(MAP), SIDE = MAP.lines[LINE].sidefront;
const mapOf = async (m) => (await m.c.rpc("sim.tic").catch(() => ({})))?.map;
const all = (set) => [set.server, ...set.clients];
const mark = (set) => new Map(all(set).map((m) => [m, readEngineLog(m.inst).length]));
const since = (m, marks) => readEngineLog(m.inst).slice(marks.get(m) ?? 0);
const switchOf = async (m) => (await readWorld(m.c)).sides.find((s) => s.i === SIDE)?.mid;
// [Doruk-Aksoy] Runs a fixture script on the server, and returns what its log says since.
async function puke(set, text) {
  const before = mark(set);
  await cap.exec(set.server.c, `puke ${text}`, { quietMs: 250 });
  await cap.waitTics(set.server.c, 3).catch(() => {});
  return since(set.server, before);
}

// [Doruk-Aksoy] Every machine's fault of not being on `map`, now.
async function whereFaults(set, map, what) {
  const faults = [];
  for (const m of all(set)) { const at = await mapOf(m); if (at !== map) faults.push(`${what}: ${who(m)} is on ${at}, not ${map}`); }
  return faults;
}
async function allArrive(set, map, what) {
  const got = await Promise.all(all(set).map(async (m) => ((await arriveOn(m, map)) ? null : `${what}: ${who(m)} never arrived on ${map}`)));
  await cap.waitTics(set.server.c, 35);
  return got.filter(Boolean);
}
// [Doruk-Aksoy] A client's player uses the switch before it, and the server's log since.
async function use(set, m) {
  const before = mark(set);
  await cap.exec(m.c, "+use", { quietMs: 80 });
  await cap.waitTics(set.server.c, 6);
  await cap.exec(m.c, "-use", { quietMs: 80 });
  await cap.waitTics(set.server.c, 10);
  return since(set.server, before);
}
const BY_SWITCH = { kind: KIND.NORMAL, source: SOURCE.LINE, line: LINE, map: "MAP02" };
export const useFaults = (what, text, player, held) => {
  const got = reports(text);
  return [...reportFaults(what, got[0], { ...BY_SWITCH, player, held }), ...(got.length > 1 ? [`${what}: ${got.length} events, not one`] : [])];
};
// [Doruk-Aksoy] To MAP01 again with the answer HOLD.
async function again(set) {
  await cap.exec(set.server.c, "changemap MAP01", { quietMs: 300 });
  const faults = await allArrive(set, "MAP01", "back to MAP01");
  await puke(set, `10 ${ANSWER.HOLD}`);
  return faults;
}
async function nothingHeld(set, what) {
  const r = resumes(await puke(set, "12"));
  return r[0] === 0 ? [] : [`${what}: fua_ResumeLevelExit returned ${r[0]}, not 0`];
}

// [Doruk-Aksoy] Two players' uses, a held brain death, a late joiner, and the resume.
export async function judgeHeld(set) {
  const faults = [];
  const [one, two] = set.clients;
  const start = mark(set);
  await puke(set, `10 ${ANSWER.HOLD}`);
  faults.push(...useFaults("player 1's use", await use(set, one), one.player, 0));
  await cap.waitTics(set.server.c, 50);
  for (const m of all(set)) { const shows = await switchOf(m); if (shows !== "SW1STRTN") faults.push(`after the held use ${who(m)} shows ${shows}`); }
  faults.push(...useFaults("player 2's use", await use(set, two), two.player, 1));
  faults.push(...reportFaults("the brain's death", reports(await puke(set, `14 ${BRAIN_TID}`))[0], { kind: KIND.NORMAL, source: SOURCE.BOSS, held: 1, player: -1, tid: BRAIN_TID, map: "MAP02" }));
  await cap.waitTics(set.server.c, 70);
  faults.push(...await whereFaults(set, "MAP01", "with the exits held"));
  const late = await addClient(set, { role: "latejoin" });
  await cap.waitTics(set.server.c, 35);
  faults.push(...useFaults("the late joiner's use", await use(set, late), late.player, 1));
  faults.push(...await whereFaults(set, "MAP01", "with a late joiner"));
  for (const m of all(set)) if (exitMessages(since(m, start)).length) faults.push(`${who(m)} heard "exited the level." while it was held`);
  await puke(set, "12");
  faults.push(...await allArrive(set, "MAP02", "the resume"));
  for (const m of all(set)) { const n = exitMessages(since(m, start)).length; if (n !== 1) faults.push(`${who(m)} heard "exited the level." ${n} times over the resume, not once`); }
  return faults;
}

// [Doruk-Aksoy] changemap and nextmap while held, then a player who leaves before its exit is resumed.
export async function judgeOverridden(set) {
  const faults = [];
  const [one, two] = set.clients;
  await puke(set, `10 ${ANSWER.HOLD}`);
  for (const [command, map] of [["changemap MAP03", "MAP03"], ["nextmap", "MAP02"]]) {
    faults.push(...useFaults(`the use before ${command}`, await use(set, one), one.player, 0));
    const before = mark(set);
    await cap.exec(set.server.c, command, { quietMs: 300 });
    faults.push(...await allArrive(set, map, `${command} while held`));
    if (reports(since(set.server, before)).length) faults.push(`${command} fired the event`);
    faults.push(...await nothingHeld(set, `after ${command}`), ...await again(set));
  }
  faults.push(...useFaults("the leaving player's use", await use(set, two), two.player, 0));
  const before = mark(set);
  await cap.exec(two.c, "disconnect", cap.SLOW_COMMAND);
  await cap.waitTics(set.server.c, 35);
  // [Doruk-Aksoy] Out of the set while the others change map, and back in it to be stopped with them.
  set.clients = [one];
  try {
    faults.push(...reportFaults("after its player left the held exit", reports(await puke(set, "11"), "zxinfo")[0], { ...BY_SWITCH, held: 1, player: -1 }));
    await puke(set, "12");
    faults.push(...await allArrive(set, "MAP02", "the resume without its player"));
    for (const m of [set.server, one]) if (exitMessages(since(m, before)).length) faults.push(`${who(m)} heard a player who left exit the level`);
  } finally { set.clients.push(two); }
  return faults;
}

// [Doruk-Aksoy] The time limit running out while an exit is held.
export async function judgeTimeLimit(set) {
  await puke(set, `10 ${ANSWER.HOLD}`);
  const faults = useFaults("the use before the time limit", await use(set, set.clients[0]), set.clients[0].player, 0);
  await cap.exec(set.server.c, "timelimit 0.05", { quietMs: 200 });
  faults.push(...await allArrive(set, "MAP02", "the time limit while held"));
  await cap.exec(set.server.c, "timelimit 0", { quietMs: 200 });
  return [...faults, ...await nothingHeld(set, "after the time limit")];
}

// [Doruk-Aksoy] A held exit, then the mission lost and restarted: nothing held in the new round, whose own exit works.
export async function judgeSurvival(set) {
  const sc = set.server.c, one = set.clients[0];
  await cap.waitTics(sc, 35 * (COUNTDOWN + 3));
  await puke(set, `10 ${ANSWER.HOLD}`);
  const faults = useFaults("the use in survival", await use(set, one), one.player, 0);
  for (const m of set.clients) await cap.exec(m.c, "kill", { quietMs: 100 });
  // [Doruk-Aksoy] The mission's failure shows for a few seconds, then the round counts down again.
  await cap.waitTics(sc, 35 * (COUNTDOWN + 14), { timeoutMs: 60000 });
  faults.push(...await whereFaults(set, "MAP01", "after the restart"));
  const info = reports(await puke(set, "11"), "zxinfo")[0];
  if (info?.held !== 0) faults.push(`the new round began with held ${info?.held}`);
  faults.push(...useFaults("the use in the new round", await use(set, one), one.player, 0));
  await puke(set, "12");
  return [...faults, ...await allArrive(set, "MAP02", "the new round's exit")];
}

// [Doruk-Aksoy] The guide's vote with two players: one is not enough however often, both are, and one who leaves is no longer waited for.
export async function judgeVote(set) {
  const faults = [];
  const [one, two] = set.clients;
  const sc = set.server.c;
  const prints = [];
  for (const m of set.clients) prints.push([m, await logPrints(m.c)]);
  for (const n of [1, 2]) {
    await use(set, one);
    await cap.waitTics(sc, 60);
    faults.push(...await whereFaults(set, "MAP01", `after player 1's use ${n}`));
  }
  for (const [m, read] of prints) if (!/1 of 2 players ready for MAP02/.test(read())) faults.push(`${who(m)} was not told that 1 of 2 players is ready`);
  await use(set, two);
  faults.push(...await allArrive(set, "MAP02", "both players' votes"));
  await cap.exec(sc, "changemap MAP01", { quietMs: 300 });
  faults.push(...await allArrive(set, "MAP01", "back to MAP01"));
  await use(set, one);
  await cap.waitTics(sc, 60);
  faults.push(...await whereFaults(set, "MAP01", "with player 2 still to vote"));
  await cap.exec(two.c, "disconnect", cap.SLOW_COMMAND);
  set.clients = [one];
  try { faults.push(...await allArrive(set, "MAP02", "the vote after player 2 left")); } finally { set.clients.push(two); }
  return faults;
}

const JUDGES = {
  vote: [judgeVote, "the guide's vote waited for both players, took no second vote from one, and stopped waiting for a player who left"],
  held: [judgeHeld, "held exits kept everyone on MAP01 with the switch back up and no message, the brain's death and a late joiner included, and the resume took all to MAP02 with one message"],
  overridden: [judgeOverridden, "changemap and nextmap ended the level at once with nothing held after, and an exit whose player left resumed without naming them"],
  timelimit: [judgeTimeLimit, "the time limit ended the level while an exit was held"],
  survival: [judgeSurvival, "a survival restart forgot the held exit and the new round's own worked"],
};

export async function judgeNetplay(set, label, { config }) {
  const [judge, passed] = JUDGES[config.name];
  await cap.waitTics(set.server.c, 20);
  return result(label, await judge(set), passed);
}

const LEVEL3 = { fua_snap_nolegacy: 3 };
export const CONFIGS = onSnapshots([
  { name: "held", players: 2, serverCvars: LEVEL3 },
  { name: "overridden", players: 2, serverCvars: LEVEL3 },
  { name: "timelimit", players: 1, serverCvars: { ...LEVEL3, deathmatch: 1 } },
  { name: "survival", players: 1, serverCvars: { ...LEVEL3, survival: 1, sv_survivalcountdowntime: COUNTDOWN } },
]);

// [Doruk-Aksoy] The guide's vote example in place of the fixture, left out when no zt-bcc is found to compile it.
export function voteConfigs(library = guideLibrary("fuavote")) {
  return library ? onSnapshots([{ name: "vote", players: 2, serverCvars: LEVEL3, wad: buildNetLevelExitPk3(library) }]) : [];
}

runScenarioIfMain(import.meta.url, () => ({ name: "netlevelexit", wad: buildNetLevelExitPk3(), maps: ["MAP01"], configs: [...CONFIGS, ...voteConfigs()], judgeNetplay }), compareNetplay);
