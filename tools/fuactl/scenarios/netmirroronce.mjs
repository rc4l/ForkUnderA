// [Kaori-Chani] Three monsters whose rounds each spawn one client-side marker, timed by A_SetTics,
// which a mirror never runs: exit 0 when each client makes one marker a round in each lane, as a
// mirror runs a state's actions once for each server tic and runs one a record lands it in.
//
// usage:  node scenarios/netmirroronce.mjs
import fs from "node:fs";
import os from "node:os";
import path from "node:path";
import { UdmfMap, wad, mapLumps, pk3 } from "../src/udmf.mjs";
import { acsScripts, callSpecial, PCD, SCRIPT } from "../src/acs.mjs";
import { SPECIAL } from "../src/doomnums.mjs";
import { runScenarioIfMain, compareNetplay } from "../src/template.mjs";
import * as cap from "../src/capture.mjs";
import { addPlayerStarts, actorRows, who, result } from "../src/netacs.mjs";
import { readEngineLog, SNAP_SERVER_CVARS, LEGACY_SERVER_CVARS } from "../src/netplay.mjs";
import { JUMPLOG, jumpLines, recordVerdicts, onceRuns } from "./nettracersmoke.mjs";

// [Kaori-Chani] The lanes: a record landing on the spawning state a mirror lags behind, one landing
// past a zero-tic spawning state, and a record setting a mirror back before one it ran.
export const LANES = [
  { name: "on", actor: "ZxOnceOn", ed: 20491, mark: "ZxOnceMarkOn", y: 384 },
  { name: "past", actor: "ZxOncePast", ed: 20492, mark: "ZxOnceMarkPast", y: 512 },
  { name: "twice", actor: "ZxOnceTwice", ed: 20493, mark: "ZxOnceMarkTwice", y: 640 },
];
export const ONCE_TID = 31, ROUNDS = 20, LEAD_TICS = 350;
// [Kaori-Chani] The loop lane: one 4-tic state looping onto itself, a marker each time round,
// LOOPS times before its script ends it, whose qstate never changes as it goes round (c44d9).
export const LOOP = { name: "loop", actor: "ZxOnceLoop", ed: 20494, mark: "ZxOnceMarkLoop",
  y: 768 };
export const LOOPS = 40, LOOP_TICS = 4, LOOP_DONE = "LoopDone";
// [Kaori-Chani] The tics the loop's script waits before ending it, inside its last time round
// whether the script first runs on the tic the loop began or the next.
export const LOOP_DELAY = LOOP_TICS * LOOPS - 3;
// [Kaori-Chani] The server-only scripts each lane starts, one pair a lane as ACS_NamedExecute
// starts no script already running, and the line each logs.
export const startScript = (lane) => `ZxOnceStart_${lane.name}`;
export const doneScript = (lane) => `ZxOnceDone_${lane.name}`;
export const startLog = (lane) => `zxonce ${lane.name} start`;
export const doneLog = (lane) => `zxonce ${lane.name} done`;
// [Kaori-Chani] The tics past the rounds' end the judge waits for the servers' last lines; the
// longest round is the twice lane's 18.
export const ROUND_TICS = 18, MORE = 350;
export const ROOM = [1024, 1024], LANE_X = 256;
// [Kaori-Chani] How far ahead of its lane's monster each round's marker spawns, a step a round,
// so a client's markers name their rounds.
export const STEP = 8;

const spawn = (mark, i) => `A_SpawnItemEx("${mark}", ${STEP * i}, 0, 0, 0, 0, 0, 0, `
  + "SXF_NOCHECKPOSITION | SXF_CLIENTSIDE)";

// [Kaori-Chani] A round of each lane. On: the server leaves A after 2 tics and the mirror after
// 10, so the record of B finds it behind. Past: the same, with a zero-tic spawner before C.
// Twice: the server stays in A 10 tics and the mirror 1, so the record of A sets it back from B.
export const ROUND = {
  on: (m, i) => `    TROO A 10 A_SetTics(2)\n    TROO B 4 ${spawn(m, i)}\n    TROO C 8\n`,
  past: (m, i) => `    TROO A 10 A_SetTics(2)\n    TROO B 0 ${spawn(m, i)}\n    TROO C 4\n`
    + "    TROO D 8\n",
  twice: (m, i) => `    TROO A 1 A_SetTics(10)\n    TROO B 4 ${spawn(m, i)}\n    TROO C 4\n`,
};

const rounds = (lane) => Array.from({ length: ROUNDS }, (_, i) => `  R${i}:\n`
  + ROUND[lane.name](lane.mark, i)).join("");

// [Kaori-Chani] A lane's marker, which a client makes and keeps past the judge.
const markActor = (mark) => `
Actor ${mark}
{
  +CLIENTSIDEONLY
  +NOINTERACTION
  States
  {
  Spawn:
    TNT1 A 3000
    Stop
  }
}
`;

// [Kaori-Chani] Each lane wakes on a puke, waits out the lead-in, runs its rounds once and holds.
const actor = (lane) => `
Actor ${lane.actor} ${lane.ed}
{
  Monster
  Radius 16
  Height 56
  Health 1000
  +LOOKALLAROUND
  States
  {
  Spawn:
    TROO A 2 A_Look
    Loop
  See:
    TROO A ${LEAD_TICS}
    TROO A 0 ACS_NamedExecute("${startScript(lane)}", 0)
${rounds(lane)}  Done:
    TROO A 0 ACS_NamedExecute("${doneScript(lane)}", 0)
    TROO A -1
    Stop
  }
}
${markActor(lane.mark)}`;

// [Kaori-Chani] The loop lane's monster: after the lead-in, one state looping onto itself until
// its script sets it on.
const loopActor = () => `
Actor ${LOOP.actor} ${LOOP.ed}
{
  Monster
  Radius 16
  Height 56
  Health 1000
  +LOOKALLAROUND
  States
  {
  Spawn:
    TROO A 2 A_Look
    Loop
  See:
    TROO A ${LEAD_TICS}
    TROO A 0 ACS_NamedExecute("${startScript(LOOP)}", 0)
  Looping:
    TROO E ${LOOP_TICS} ${spawn(LOOP.mark, 0)}
    Loop
  ${LOOP_DONE}:
    TROO A 0 ACS_NamedExecute("${doneScript(LOOP)}", 0)
    TROO A -1
    Stop
  }
}
${markActor(LOOP.mark)}`;

export const DECORATE = LANES.map(actor).join("") + loopActor();

export const STRINGS = [...LANES.flatMap((l) => [startLog(l), doneLog(l)]), startLog(LOOP),
  doneLog(LOOP), LOOP_DONE];
const logLine = (i) => [PCD.BEGINPRINT, PCD.PUSHNUMBER, i, PCD.PRINTSTRING, PCD.ENDLOG,
  PCD.TERMINATE];

// [Kaori-Chani] The loop's start: it logs, waits LOOP_DELAY tics and sets its activator, the loop
// lane's monster, to LOOP_DONE.
export const LOOP_START = [...logLine(2 * LANES.length).slice(0, -1), PCD.DELAYDIRECT,
  LOOP_DELAY, PCD.PUSHNUMBER, 0, PCD.PUSHNUMBER, STRINGS.indexOf(LOOP_DONE), PCD.TAGSTRING,
  PCD.PUSHNUMBER, 0, PCD.SETACTORSTATE, PCD.DROP, PCD.TERMINATE];

// [Kaori-Chani] Script 1, puked on the server, wakes the lanes; the named ones only log.
export const SCRIPTS = [
  { number: 1, type: SCRIPT.CLOSED,
    code: [...callSpecial(SPECIAL.Thing_Activate, [ONCE_TID]), PCD.TERMINATE] },
  ...LANES.flatMap((l, k) => [
    { name: startScript(l), type: SCRIPT.CLOSED, code: logLine(2 * k) },
    { name: doneScript(l), type: SCRIPT.CLOSED, code: logLine(2 * k + 1) }]),
  { name: startScript(LOOP), type: SCRIPT.CLOSED, code: LOOP_START },
  { name: doneScript(LOOP), type: SCRIPT.CLOSED, code: logLine(2 * LANES.length + 1) },
];

export function buildOnceMap() {
  const m = new UdmfMap();
  m.room(0, 0, ROOM[0], ROOM[1], { heightfloor: 0, heightceiling: 256, texturefloor: "FLOOR4_8",
    textureceiling: "CEIL3_5", lightlevel: 192 }, () => ({ side: { texturemiddle: "STARTAN2" } }));
  m.thing({ x: 640, y: 512, angle: 180, type: 1 });
  addPlayerStarts(m, [[640, 384], [640, 640], [768, 512]]);
  for (const lane of LANES)
    m.thing({ x: LANE_X, y: lane.y, angle: 0, type: lane.ed, id: ONCE_TID, dormant: true });
  m.thing({ x: LANE_X, y: LOOP.y, angle: 0, type: LOOP.ed, id: ONCE_TID, dormant: true });
  return m;
}

export function buildOncePk3() {
  const behavior = acsScripts(SCRIPTS, STRINGS);
  return pk3([
    { name: "maps/MAP01.wad", data: wad(mapLumps("MAP01", buildOnceMap(), { behavior })) },
    { name: "decorate.txt", data: DECORATE },
  ]);
}

// [Kaori-Chani] How often a machine's console shows a line.
export const lineCount = (text, line) => String(text || "").split(line).length - 1;

// [Kaori-Chani] A marker's round, from its distance to its lane's monster, or -1 where that names
// none.
export function roundOf(row, lane) {
  const step = Math.hypot(row.x - LANE_X, row.y - lane.y) / STEP;
  const i = Math.round(step);
  return (Math.abs(step - i) < 0.25 && i >= 0 && i < ROUNDS) ? i : -1;
}

// [Kaori-Chani] Each lane's markers among a machine's rows, by lane name: a count for each round
// and the markers naming none.
export function markRounds(rows) {
  const by = Object.fromEntries(LANES.map((l) => [l.name,
    { rounds: Array(ROUNDS).fill(0), stray: 0 }]));
  for (const r of rows || []) {
    const lane = LANES.find((l) => l.mark === r.c);
    if (!lane) continue;
    const i = roundOf(r, lane);
    if (i < 0) by[lane.name].stray += 1;
    else by[lane.name].rounds[i] += 1;
  }
  return by;
}

// [Kaori-Chani] Each lane's markers, by lane name.
export const markCounts = (rows) => Object.fromEntries(Object.entries(markRounds(rows))
  .map(([name, m]) => [name, m.rounds.reduce((a, b) => a + b, 0) + m.stray]));

// [Kaori-Chani] A lane's rounds without one marker, as "rN xC", and the markers naming no round.
export function offRounds(m) {
  const off = m.rounds.map((c, i) => [i, c]).filter(([, c]) => c !== 1)
    .map(([i, c]) => `r${i} x${c}`);
  if (m.stray) off.push(`${m.stray} in no round`);
  return off;
}

// [Kaori-Chani] The server's faults: a lane not run once through, or a marker, which only a client
// makes.
export function serverFaults(text, counts) {
  const faults = [];
  for (const l of LANES)
    if (lineCount(text, startLog(l)) !== 1 || lineCount(text, doneLog(l)) !== 1)
      faults.push(`its ${l.name} lane logged ${lineCount(text, startLog(l))} starts and `
        + `${lineCount(text, doneLog(l))} ends of the rounds, not one each`);
  const made = LANES.filter((l) => counts[l.name]);
  if (made.length)
    faults.push(`it made ${made.map((l) => `${counts[l.name]} ${l.mark}`).join(", ")}, which only `
      + "a client makes");
  return faults;
}

// [Kaori-Chani] A client's faults: a lane without one marker for each of the server's rounds, with
// the rounds off one.
export function clientFaults(by) {
  return LANES.filter((l) => offRounds(by[l.name]).length).map((l) => {
    const m = by[l.name];
    const made = m.rounds.reduce((a, b) => a + b, 0) + m.stray;
    return `it made ${made} ${l.mark} for the ${l.name} lane's ${ROUNDS} rounds `
      + `(${offRounds(m).join(", ")})`;
  });
}

// [Kaori-Chani] A machine's loop markers.
export const loopCount = (rows) => (rows || []).filter((r) => r.c === LOOP.mark).length;

// [Kaori-Chani] The server's loop faults: its lane not run once through, or a marker.
export function loopServerFaults(text, made) {
  const faults = [];
  if (lineCount(text, startLog(LOOP)) !== 1 || lineCount(text, doneLog(LOOP)) !== 1)
    faults.push(`its loop lane logged ${lineCount(text, startLog(LOOP))} starts and `
      + `${lineCount(text, doneLog(LOOP))} ends, not one each`);
  if (made) faults.push(`it made ${made} ${LOOP.mark}, which only a client makes`);
  return faults;
}

// [Kaori-Chani] A client's loop fault: other than one marker each time round the server went.
export const loopClientFaults = (made) => ((made === LOOPS) ? []
  : [`it made ${made} ${LOOP.mark} for the loop lane's ${LOOPS} times round`]);

// [Kaori-Chani] Looping's index among the loop monster's states, after Spawn, See and See's call.
export const LOOP_STATE = 3;

// [Kaori-Chani] A client's loop rounds from its draw log by server tic, those run twice, and those
// B.45 excuses, from a lap-late exit record's dated entry to its newest (c44d11).
export function loopRounds(text, id) {
  const runs = onceRuns(text).filter((r) => (r.id === id) && (r.state === LOOP_STATE))
    .map((r) => r.clock);
  const exits = recordVerdicts(text).filter((v) => (v.id === id) && (v.state > LOOP_STATE)
    && (v.age >= LOOP_TICS));
  const rounds = [...new Set(runs)].sort((a, b) => a - b);
  const twice = rounds.filter((c) => runs.indexOf(c) !== runs.lastIndexOf(c));
  const excused = rounds.filter((c) => exits.some((v) => (c >= v.newest - v.age - 1)
    && (c <= v.newest)));
  return { runs: runs.length, rounds, twice, excused };
}

// [Kaori-Chani] A client's loop faults by its rounds: one run twice, markers not one a run, or
// other than LOOPS rounds once B.45's are set aside (c44d11).
export function loopRoundFaults(r, made) {
  const faults = [];
  if (r.twice.length)
    faults.push(`its loop mirror ran ${r.twice.length} rounds twice (`
      + `${r.twice.slice(0, 3).join(", ")})`);
  if (made !== r.runs)
    faults.push(`it made ${made} ${LOOP.mark} for its loop mirror's ${r.runs} runs`);
  if (r.rounds.length - r.excused.length !== LOOPS)
    faults.push(`its loop mirror ran ${r.rounds.length} rounds, ${r.excused.length} excused as `
      + `B.45, for the loop lane's ${LOOPS}`);
  return faults;
}

// [Kaori-Chani] The rounds B.45 excuses, named in the result line so they stay in sight (c44d11).
export const b45Text = (r) => `B.45 excuses ${r.excused.length
  ? `rounds ${r.excused.join(", ")}` : "none"}`;

// [Kaori-Chani] Each lane's monster's net id on the server, by lane name, 0 where none stands.
export function laneIds(rows) {
  return Object.fromEntries(LANES.map((l) => [l.name,
    (rows || []).find((r) => (r.c === l.actor) && r.netid)?.netid || 0]).concat([[LOOP.name,
    (rows || []).find((r) => (r.c === LOOP.actor) && r.netid)?.netid || 0]]));
}

// [Kaori-Chani] Each machine's draw lines since its mark, saved a file a machine, as "name file".
function saveDrawLogs(machines, names, label, from) {
  return machines.map((m, i) => {
    const file = path.join(os.tmpdir(),
      `fua-netmirroronce-${label.replace(/\W+/g, "-")}-${i}.log`).replace(/\\/g, "/");
    fs.writeFileSync(file, `${jumpLines(readEngineLog(m.inst).slice(from.get(m))).join("\n")}\n`);
    return `${names[i]} ${file}`;
  });
}

export async function judgeNetplay(set, label, { config } = {}) {
  const sc = set.server.c;
  // [Kaori-Chani] A loop-only config judges the loop lane alone, under its holdback.
  const rounds = !config?.loopOnly;
  const machines = [set.server, ...set.clients];
  // [Kaori-Chani] A config judging its loop by its runs reads them from the draw log (c44d11).
  const byRuns = Boolean(config?.byRuns);
  // [Kaori-Chani] FUA_JUMPLOG=1 turns on every machine's draw log, its verdicts and run-once lines.
  const logged = JUMPLOG || byRuns;
  const from = logged ? new Map(machines.map((m) => [m, readEngineLog(m.inst).length])) : null;
  if (logged)
    for (const m of machines) await cap.exec(m.c, "fua_snap_debug_jumplog 1", { quietMs: 120 });
  const heard = cap.listen(sc);
  if (config?.holdback) {
    await cap.exec(sc, `fua_snap_debug_holdbackgap ${config.holdbackGap}`, { quietMs: 100 });
    await cap.exec(sc, `fua_snap_debug_holdback ${config.holdback}`, { quietMs: 100 });
  }
  await cap.exec(sc, "puke 1", { quietMs: 100 });
  const end = LEAD_TICS + Math.max(ROUNDS * ROUND_TICS, LOOPS * LOOP_TICS) + MORE;
  const done = () => [...LANES, LOOP].every((l) => lineCount(heard.text(), doneLog(l)));
  for (let t = 0; t < end && !done(); t += 5)
    await cap.waitTics(sc, 5);
  if (config?.holdback) await cap.exec(sc, "fua_snap_debug_holdback 0", { quietMs: 100 });
  await cap.waitTics(sc, 35);
  const text = heard.text();
  heard.off();
  const serverRows = await actorRows(sc, { all: true });
  const ids = laneIds(serverRows);
  const faults = [...(rounds ? serverFaults(text, markCounts(serverRows)) : []),
    ...loopServerFaults(text, loopCount(serverRows))].map((f) => `${who(set.server)}: ${f}`);
  const named = [];
  for (const m of set.clients) {
    const rows = await actorRows(m.c, { all: true });
    const by = markRounds(rows);
    if (rounds) faults.push(...clientFaults(by).map((f) => `${who(m)}: ${f}`));
    const loop = byRuns ? loopRounds(readEngineLog(m.inst).slice(from.get(m)), ids.loop) : null;
    const made = loopCount(rows);
    faults.push(...(loop ? loopRoundFaults(loop, made) : loopClientFaults(made))
      .map((f) => `${who(m)}: ${f}`));
    const counts = LANES.map((l) => {
      const off = offRounds(by[l.name]);
      const made = by[l.name].rounds.reduce((a, b) => a + b, 0) + by[l.name].stray;
      return `${made} ${l.name}${off.length ? ` (${off.join(", ")})` : ""}`;
    });
    named.push(`${who(m)} ${counts.join(", ")}, ${loopCount(rows)} loop`
      + `${loop ? ` (${b45Text(loop)})` : ""}`);
  }
  const r = result(label, faults, byRuns ? `each client runs each of the loop's ${LOOPS} rounds `
    + "once, the server's count less the rounds B.45 excuses"
    : `each client makes one marker a round in each lane, ${ROUNDS}, and ${LOOPS} in the loop`);
  let logs = "";
  if (logged) {
    const files = saveDrawLogs(machines, [who(set.server), ...set.clients.map(who)], label, from);
    logs = `; lane ids: ${[...LANES, LOOP].map((l) => `${l.name} ${ids[l.name]}`).join(", ")}`
      + `; draw logs: ${files.join(", ")}`;
  }
  return { ...r, line: `${r.line}; ${named.join("; ")}${logs}` };
}

// [Kaori-Chani] Held datagrams, half of them a dozen late, to put the loop's mirror out of phase
// with the records that set it, so a record's entry decides whether it runs again (c44d9).
export const HOLDBACK = 50, HOLDBACK_GAP = 12;

// [Kaori-Chani] Legacy as the control, each client's copy running A_SetTics, then level 3.
export const CONFIGS = [
  { name: "legacy", players: 1, observers: 1, serverCvars: LEGACY_SERVER_CVARS },
  { name: "snap3", players: 1, observers: 1,
    serverCvars: { ...SNAP_SERVER_CVARS, fua_snap_nolegacy: 3 } },
  { name: "snap3hold", players: 1, observers: 1, loopOnly: true, byRuns: true, holdback: HOLDBACK,
    holdbackGap: HOLDBACK_GAP, serverCvars: { ...SNAP_SERVER_CVARS, fua_snap_nolegacy: 3 } },
];

runScenarioIfMain(import.meta.url, () => ({ name: "netmirroronce", wad: buildOncePk3(),
  maps: ["MAP01"], configs: CONFIGS, judgeNetplay }), compareNetplay);
