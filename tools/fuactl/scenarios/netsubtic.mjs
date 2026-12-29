// [Doruk-Aksoy] Frames shorter than a tic on level-3 mirrors (features/subtic): exit 0 when each client enters every
// frame of a 0.75-tic chain, and of a chain the server's ACS plays at 0.8, once and on the server tic its time gives it,
// runs each lap of a 0.25-tic loop that visits its states twice a tic on the tic the server ran it, has a server-spawned
// actor whose first frames are under a tic enter its long last frame on the server's tic, and, a late joiner too, runs
// each lap of a 0.75-tic loop it joined mid-run on the server's tic; each lane beside a whole-tic twin, which shows a
// fault is the fraction's and not the lane's.
//
// usage:  node scenarios/netsubtic.mjs
import fs from "node:fs";
import os from "node:os";
import path from "node:path";
import { UdmfMap, wad, mapLumps, pk3 } from "../src/udmf.mjs";
import { acsScripts, callSpecial, callFunc, ACSF, PCD, SCRIPT, SCRIPTF } from "../src/acs.mjs";
import { SPECIAL } from "../src/doomnums.mjs";
import { runScenarioIfMain, compareNetplay } from "../src/template.mjs";
import * as cap from "../src/capture.mjs";
import { addPlayerStarts, actorRows, who, result } from "../src/netacs.mjs";
import { readEngineLog, addClient, SNAP_SERVER_CVARS } from "../src/netplay.mjs";
import { jumpLines, onceRuns } from "./nettracersmoke.mjs";

// [Doruk-Aksoy] The chain lanes: ROUNDS rounds of two frames, each frame `tics` long, unrolled so each frame is a state of
// its own and its marker names its round; the first is the control, whose start also sets the client's clock against the
// server's.
export const CHAINS = [
  { name: "whole", actor: "ZxSubChainWhole", ed: 20501, tics: 1, y: 192 },
  { name: "frac", actor: "ZxSubChainFrac", ed: 20502, tics: 0.75, y: 320 },
  // [Doruk-Aksoy] Whole frames the server's ACS sets to play at 0.8 (an exact factor), which a client hears only by the wire.
  { name: "sped", actor: "ZxSubChainSped", ed: 20505, tics: 1, speed: 0.8, tid: 32, y: 704 },
  // [Doruk-Aksoy] Whole frames its class plays at 2, which every client knows: SetState passes each half-tic frame, spawner and all.
  { name: "csped", actor: "ZxSubChainClassSped", ed: 20508, tics: 1, speed: 2, classSpeed: true, y: 960 },
];
// [Doruk-Aksoy] The loop lanes: a two-frame loop whose zero-tic frame between them logs each lap on the server, which
// LOOP_TICS later its script ends; the quarter lane goes round twice a tic.
export const LOOPS = [
  { name: "wloop", actor: "ZxSubLoopWhole", ed: 20503, tics: 1, y: 448 },
  { name: "qloop", actor: "ZxSubLoopQuarter", ed: 20504, tics: 0.25, y: 576 },
  // [Doruk-Aksoy] One spawner in a half-tic loop, which a whole-tic look ahead finds on every step.
  { name: "hloop", actor: "ZxSubLoopHalf", ed: 20509, tics: 0.5, y: 64 },
];
// [Doruk-Aksoy] The join lanes: loops that the judge's script sets going and later removes, running through a late joiner's
// arrival, so the joiner's mirror must take its phase and carry from the wire.
export const JOINS = [
  { name: "jwhole", actor: "ZxSubJoinWhole", ed: 20506, tics: 1, y: 832 },
  { name: "jfrac", actor: "ZxSubJoinFrac", ed: 20507, tics: 0.75, y: 896 },
];
// [Doruk-Aksoy] The first-frame lanes: actors the server spawns, three short frames and then H, whose entry the server
// logs.
export const FIRSTS = [
  { name: "fwhole", actor: "ZxSubFirstWhole", tics: 1, x: 896 },
  { name: "ffrac", actor: "ZxSubFirstFrac", tics: 0.5, x: 960 },
];
export const FRAMES = ["E", "F"], FIRST_FRAMES = ["E", "F", "G"];
export const ROUNDS = 20, LEAD_TICS = 210, LOOP_TICS = 40, FIRST_COUNT = 10, FIRST_GAP = 7, FIRST_HOLD = 1000, MORE = 140;
export const LANE_TID = 31, JOIN_TID = 33, JOIN_TICS = 140, JOIN_EDGE = 2, RUN = "Melee", LANE_X = 192, STEP = 8, FIRST_Y = 96, FIRST_STEP = 48;
export const ROOM = [1024, 1024];
// [Doruk-Aksoy] State indices: a lane's first chain or loop frame follows Spawn, See and See's call, a loop's E its lap's
// log; a join lane's E follows its Spawn and its lap's log; a first-frame actor's H follows its three short frames.
export const LANE_FIRST_STATE = 3, LOOP_E_STATE = 4, JOIN_E_STATE = 2, FIRST_H_STATE = 3;

const mark = (lane, frame) => `ZxSubMark_${lane.name}_${frame}`;
const spawn = (m, i) => `A_SpawnItemEx("${m}", ${STEP * i}, 0, 0, 0, 0, 0, 0, SXF_NOCHECKPOSITION | SXF_CLIENTSIDE)`;
export const startLog = (lane) => `zxsub ${lane.name} start`;
export const doneLog = (lane) => `zxsub ${lane.name} done`;
export const lapLog = (lane) => `zxsub ${lane.name} lap`;
export const enterLog = (lane) => `zxsub ${lane.name} enter`;
const scriptOf = (log) => `Zx_${log.replace(/\W+/g, "_")}`;
const now = (log) => `ACS_NamedExecuteWithResult("${scriptOf(log)}")`;
export const LOOP_DONE = "LoopDone";

// [Doruk-Aksoy] A marker, which a client makes and keeps past the judge unless given a shorter life.
const markActor = (m, life = 3000) => `
Actor ${m}
{
  +CLIENTSIDEONLY
  +NOINTERACTION
  States
  {
  Spawn:
    TNT1 A ${life}
    Stop
  }
}
`;

// [Doruk-Aksoy] The states every lane's monster starts with: woken by a puke, it waits out the lead-in, then `start` runs.
const laneHead = (lane, start) => `
Actor ${lane.actor} ${lane.ed}
{
  ${lane.classSpeed ? `fua_AnimSpeed "${RUN}", ${lane.speed}` : ""}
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
    TROO A 0 ${start}
`;

// [Doruk-Aksoy] A chain lane: its start logged on its tic, its rounds' frames under Melee (a known phase it never reaches
// by A_Chase), then its end logged and a hold.
const chainActor = (lane) => `${laneHead(lane, now(startLog(lane)))}  ${RUN}:\n${Array.from({ length: ROUNDS }, (_, i) => FRAMES.map((f) =>
  `    TROO ${f} ${lane.tics} ${spawn(mark(lane, f), i)}\n`).join("")).join("")}    TROO A 0 ${now(doneLog(lane))}
    TROO A -1
    Stop
  }
}
${FRAMES.map((f) => markActor(mark(lane, f))).join("")}`;

// [Doruk-Aksoy] A loop lane: a zero-tic frame logs the lap on its tic, E makes its marker, F ends it; its script sets LoopDone.
const loopActor = (lane) => `${laneHead(lane, `ACS_NamedExecute("${scriptOf(startLog(lane))}", 0)`)}  Looping:
    TROO E 0 ${now(lapLog(lane))}
    TROO E ${lane.tics} ${spawn(mark(lane, "E"), 0)}
    TROO F ${lane.tics}
    Loop
  ${LOOP_DONE}:
    TROO A 0 ${now(doneLog(lane))}
    TROO A -1
    Stop
  }
}
${markActor(mark(lane, "E"))}`;

// [Doruk-Aksoy] A join lane: set to Looping by a script, a record the mirror takes, a zero-tic frame logs each lap and E and F
// loop without end, E making a one-tic marker so its mirror's frames take the spawner's run-once path the other lanes take.
const joinActor = (lane) => `
Actor ${lane.actor} ${lane.ed}
{
  Monster
  Radius 16
  Height 56
  Health 1000
  States
  {
  Spawn:
    TROO A -1
    Stop
  Looping:
    TROO E 0 ${now(lapLog(lane))}
    TROO E ${lane.tics} ${spawn(mark(lane, "E"), 0)}
    TROO F ${lane.tics}
    Loop
  }
}
${markActor(mark(lane, "E"), 1)}`;

// [Doruk-Aksoy] A first-frame lane's actor: three frames each making a marker where it stands, then H, its entry logged.
const firstActor = (lane) => `
Actor ${lane.actor}
{
  Radius 8
  Height 16
  +NOGRAVITY
  States
  {
  Spawn:
${FIRST_FRAMES.map((f) => `    TROO ${f} ${lane.tics} ${spawn(mark(lane, f), 0)}\n`).join("")}    TROO H ${FIRST_HOLD} ${now(enterLog(lane))}
    Stop
  }
}
${FIRST_FRAMES.map((f) => markActor(mark(lane, f))).join("")}`;

// [Doruk-Aksoy] The refusal check's own actor, which a client spawns for itself and may time as it likes.
export const OWN = "ZxSubOwn", OWN_TID = 40, REFUSE_SCRIPT = 6, REFUSE_LOG = "zxsubc refuse";
// [Doruk-Aksoy] What a client's set answers on a server lane's actor, its own pawn and its own actor: refused, refused, set.
export const REFUSE_WANT = [0, 0, 1];
const ownActor = `
Actor ${OWN}
{
  +NOINTERACTION
  States
  {
  Spawn:
    TROO A 3000
    Stop
  }
}
`;

export const DECORATE = [ownActor, ...CHAINS.map(chainActor), ...LOOPS.map(loopActor), ...JOINS.map(joinActor), ...FIRSTS.map(firstActor)].join("");

// [Doruk-Aksoy] Every line the server logs, each by a script of its own that prints it with the tic.
export const LOGS = [...CHAINS.flatMap((l) => [startLog(l), doneLog(l)]), ...LOOPS.flatMap((l) => [startLog(l), lapLog(l), doneLog(l)]),
  ...JOINS.map(lapLog), ...FIRSTS.map(enterLog)];
export const STRINGS = [" ", LOOP_DONE, RUN, "Looping", OWN, REFUSE_LOG, ...LOGS, ...FIRSTS.map((l) => l.actor)];
const S = Object.fromEntries(STRINGS.map((s, i) => [s, i]));
const timed = (s) => [PCD.BEGINPRINT, PCD.PUSHNUMBER, S[s], PCD.PRINTSTRING, PCD.PUSHNUMBER, S[" "], PCD.PRINTSTRING, PCD.TIMER,
  PCD.PRINTNUMBER, PCD.ENDLOG];

// [Doruk-Aksoy] A loop's start: it logs, waits LOOP_TICS and sets its activator to LoopDone.
const loopStart = (lane) => [...timed(startLog(lane)), PCD.DELAYDIRECT, LOOP_TICS, PCD.PUSHNUMBER, 0, PCD.PUSHNUMBER, S[LOOP_DONE],
  PCD.TAGSTRING, PCD.PUSHNUMBER, 0, PCD.SETACTORSTATE, PCD.DROP, PCD.TERMINATE];

// [Doruk-Aksoy] Script 2: FIRST_COUNT of each first-frame actor, FIRST_GAP tics apart, each a row further along y.
const spawnFirsts = () => [...Array.from({ length: FIRST_COUNT }, (_, i) => [...FIRSTS.flatMap((l) => [
  ...callFunc(ACSF.SpawnForced, [S[l.actor], l.x * 65536, (FIRST_Y + FIRST_STEP * i) * 65536, 0, 0, 0]), PCD.DROP]),
  PCD.DELAYDIRECT, FIRST_GAP]).flat(), PCD.TERMINATE];

// [Doruk-Aksoy] Script 6, CLIENTSIDE: a client's sets on a server lane's actor, on its own pawn and on an actor it spawned,
// each answer logged.
const refuseCheck = () => {
  const set = (id) => [PCD.PUSHNUMBER, S[" "], PCD.PRINTSTRING, ...callFunc(SET_ANIM_SPEED, [S[RUN], 2 * 65536, id]), PCD.PRINTNUMBER];
  return [...callFunc(ACSF.SpawnForced, [S[OWN], 640 * 65536, 896 * 65536, 0, OWN_TID, 0]), PCD.DROP,
    PCD.BEGINPRINT, PCD.PUSHNUMBER, S[REFUSE_LOG], PCD.PRINTSTRING, ...set(LANE_TID), ...set(0), ...set(OWN_TID), PCD.ENDLOG,
    PCD.TERMINATE];
};

// [Doruk-Aksoy] A client's refusal answers, the last it logged, or null with none.
export function refuseFaults(text) {
  const got = [...String(text || "").matchAll(new RegExp(`${REFUSE_LOG} (-?\\d+) (-?\\d+) (-?\\d+)`, "g"))].pop();
  if (!got) return ["its CLIENTSIDE set logged no answers"];
  const answers = got.slice(1).map(Number);
  const names = ["a server lane's actor", "its own pawn", "its own actor"];
  return answers.map((a, i) => (a === REFUSE_WANT[i] ? null
    : `its CLIENTSIDE set on ${names[i]} ${a ? "was taken" : "was refused"}, not ${REFUSE_WANT[i] ? "taken" : "refused"}`)).filter(Boolean);
}

// [Doruk-Aksoy] A lane's tid, its own when the server's ACS sets its speed.
export const laneTid = (lane) => lane.tid || LANE_TID;
const SET_ANIM_SPEED = 24120;
// [Doruk-Aksoy] Script 1, puked on the server, sets each sped lane's Melee and wakes the lanes; script 2 spawns the first-frame
// actors; scripts 3 and 4 set the join lanes going and remove them.
export const SCRIPTS = [
  { number: 1, type: SCRIPT.CLOSED, code: [...CHAINS.filter((l) => l.speed && !l.classSpeed).flatMap((l) =>
    [...callFunc(SET_ANIM_SPEED, [S[RUN], Math.round(l.speed * 65536), l.tid]), PCD.DROP]),
  ...[...new Set([...CHAINS, ...LOOPS].map(laneTid))].flatMap((tid) => callSpecial(SPECIAL.Thing_Activate, [tid])), PCD.TERMINATE] },
  { number: 2, type: SCRIPT.CLOSED, code: spawnFirsts() },
  { number: 3, type: SCRIPT.CLOSED, code: [PCD.PUSHNUMBER, JOIN_TID, PCD.PUSHNUMBER, S.Looping, PCD.TAGSTRING, PCD.PUSHNUMBER, 0,
    PCD.SETACTORSTATE, PCD.DROP, PCD.TERMINATE] },
  { number: REFUSE_SCRIPT, type: SCRIPT.CLOSED, flags: SCRIPTF.CLIENTSIDE, code: refuseCheck() },
  { number: 4, type: SCRIPT.CLOSED, code: [...callSpecial(SPECIAL.Thing_Remove, [JOIN_TID]), PCD.TERMINATE] },
  ...LOGS.map((log) => ({ name: scriptOf(log), type: SCRIPT.CLOSED,
    code: LOOPS.some((l) => log === startLog(l)) ? loopStart(LOOPS.find((l) => log === startLog(l))) : [...timed(log), PCD.TERMINATE] })),
];

export function buildSubticMap() {
  const m = new UdmfMap();
  m.room(0, 0, ROOM[0], ROOM[1], { heightfloor: 0, heightceiling: 256, texturefloor: "FLOOR4_8", textureceiling: "CEIL3_5",
    lightlevel: 192 }, () => ({ side: { texturemiddle: "STARTAN2" } }));
  m.thing({ x: 704, y: 512, angle: 180, type: 1 });
  addPlayerStarts(m, [[704, 384], [704, 640], [768, 512]]);
  for (const lane of [...CHAINS, ...LOOPS])
    m.thing({ x: LANE_X, y: lane.y, angle: 0, type: lane.ed, id: laneTid(lane), dormant: true });
  for (const lane of JOINS) m.thing({ x: LANE_X, y: lane.y, angle: 0, type: lane.ed, id: JOIN_TID });
  return m;
}

export function buildSubticPk3() {
  const behavior = acsScripts(SCRIPTS, STRINGS);
  return pk3([
    { name: "maps/MAP01.wad", data: wad(mapLumps("MAP01", buildSubticMap(), { behavior })) },
    { name: "decorate.txt", data: DECORATE },
  ]);
}

// [Doruk-Aksoy] The tic past its first that a chain's frame k is entered: time runs ahead, so a frame starts on the tic its
// start falls in or the next, the tic its predecessor's time ran out.
export const entryOffset = (k, tics) => Math.max(0, Math.ceil(k * tics - 1e-9));
// [Doruk-Aksoy] A chain frame's length in tics at its lane's speed.
export const frameTics = (lane) => lane.tics / (lane.speed || 1);
// [Doruk-Aksoy] The tics a chain's rounds take on the server, from its start to its end.
export const chainSpan = (lane) => entryOffset(ROUNDS * FRAMES.length, frameTics(lane));

// [Doruk-Aksoy] The tics a line of `text` logged after `prefix`, each time it did.
export function logged(text, prefix) {
  const line = new RegExp(`${prefix.replace(/[.*+?^${}()|[\]\\]/g, "\\$&")} (-?\\d+)`, "g");
  return [...String(text || "").matchAll(line)].map((m) => Number(m[1]));
}

// [Doruk-Aksoy] How many of a list's entries fall on each tic.
export const perTic = (tics) => tics.reduce((m, t) => m.set(t, (m.get(t) || 0) + 1), new Map());

// [Doruk-Aksoy] The tics two per-tic counts differ on, as "tic: a/b", the first few.
export function ticDiffs(want, got, limit = 4) {
  const tics = [...new Set([...want.keys(), ...got.keys()])].sort((a, b) => a - b);
  return tics.filter((t) => (want.get(t) || 0) !== (got.get(t) || 0)).slice(0, limit)
    .map((t) => `tic ${t}: ${got.get(t) || 0} for ${want.get(t) || 0}`);
}

// [Doruk-Aksoy] Each chain lane's markers among a machine's rows, a count for each round and frame and those naming none.
export function chainMarks(rows) {
  return Object.fromEntries(CHAINS.map((lane) => {
    const by = Object.fromEntries(FRAMES.map((f) => [f, Array(ROUNDS).fill(0)]));
    let stray = 0;
    for (const r of rows || []) {
      const f = FRAMES.find((x) => r.c === mark(lane, x));
      if (!f) continue;
      const step = Math.hypot(r.x - LANE_X, r.y - lane.y) / STEP, i = Math.round(step);
      if (Math.abs(step - i) < 0.25 && i >= 0 && i < ROUNDS) by[f][i] += 1;
      else stray += 1;
    }
    return [lane.name, { by, stray }];
  }));
}

// [Doruk-Aksoy] A chain lane's markers off one a frame, as "rN F xC".
export function offMarks(m) {
  const off = FRAMES.flatMap((f) => m.by[f].map((c, i) => [i, c]).filter(([, c]) => c !== 1).map(([i, c]) => `r${i} ${f} x${c}`));
  if (m.stray) off.push(`${m.stray} in no round`);
  return off;
}

// [Doruk-Aksoy] A mirror's run-once tics for one state of one id, or of any id in a set.
export const runTics = (runs, ids, state) => runs.filter((r) => ids.has(r.id) && r.state === state).map((r) => r.clock);

// [Doruk-Aksoy] The client's clock less the server's Timer: the whole chain's first frame runs on its start's tic.
export function clockOffset(runs, ids, text) {
  const start = logged(text, startLog(CHAINS[0]))[0];
  const first = runTics(runs, new Set([ids[CHAINS[0].name]]), LANE_FIRST_STATE)[0];
  return (start === undefined || first === undefined) ? null : first - start;
}

// [Doruk-Aksoy] A chain mirror's entries out of the server's time: each frame run once, on the tic its time gives it past
// the server's start.
export function chainClockFaults(runs, id, lane, start) {
  const count = ROUNDS * FRAMES.length;
  const faults = [];
  for (let k = 0; k < count; k += 1) {
    const seen = runTics(runs, new Set([id]), LANE_FIRST_STATE + k);
    const want = start + entryOffset(k, frameTics(lane));
    if (seen.length !== 1) faults.push(`frame ${k} ran ${seen.length} times`);
    else if (seen[0] !== want) faults.push(`frame ${k} at tic ${seen[0]}, not ${want}`);
  }
  return faults.length ? [`its ${lane.name} mirror: ${faults.slice(0, 4).join(", ")}${faults.length > 4 ? ` (${faults.length} off)` : ""}`] : [];
}

// [Doruk-Aksoy] The server's own faults: each chain run once through in its time, each loop going round, no marker.
export function serverFaults(text, rows) {
  const faults = [];
  for (const lane of CHAINS) {
    const start = logged(text, startLog(lane)), done = logged(text, doneLog(lane));
    if (start.length !== 1 || done.length !== 1) faults.push(`its ${lane.name} lane logged ${start.length} starts and ${done.length} ends`);
    else if (done[0] - start[0] !== chainSpan(lane)) faults.push(`its ${lane.name} lane took ${done[0] - start[0]} tics, not ${chainSpan(lane)}`);
  }
  for (const lane of LOOPS) {
    const laps = logged(text, lapLog(lane)).length;
    if (laps < LOOP_TICS / (2 * lane.tics) - 1) faults.push(`its ${lane.name} lane ran ${laps} laps in ${LOOP_TICS} tics`);
  }
  for (const lane of FIRSTS) {
    const entered = logged(text, enterLog(lane)).length;
    if (entered !== FIRST_COUNT) faults.push(`${entered} of its ${FIRST_COUNT} ${lane.name} actors reached H`);
  }
  const own = (rows || []).filter((r) => String(r.c).startsWith("ZxSubMark_")).length;
  if (own) faults.push(`it made ${own} markers, which only a client makes`);
  return faults;
}

// [Doruk-Aksoy] A client's faults, by its rows and run-once lines against the server's log, its clock moved by `offset`.
export function clientFaults(rows, runs, ids, text, offset) {
  const faults = [];
  const marks = chainMarks(rows);
  for (const lane of CHAINS) {
    const off = offMarks(marks[lane.name]);
    if (off.length) faults.push(`its ${lane.name} lane's markers are off one a frame (${off.slice(0, 4).join(", ")})`);
    faults.push(...chainClockFaults(runs, ids[lane.name], lane, logged(text, startLog(lane))[0] + offset));
  }
  for (const lane of LOOPS) {
    // [Doruk-Aksoy] The last lap's tic races its script's LoopDone, whose record a mirror takes in its place, so it is left out.
    const laps = logged(text, lapLog(lane)).map((t) => t + offset);
    faults.push(...lapFaults(lane, laps, runTics(runs, new Set([ids[lane.name]]), LOOP_E_STATE), -Infinity, Math.max(...laps) - 1));
  }
  faults.push(...joinFaults(runs, ids, text, offset));
  for (const lane of FIRSTS) {
    const want = perTic(logged(text, enterLog(lane)).map((t) => t + offset));
    const diffs = ticDiffs(want, perTic(runTics(runs, ids[lane.name], FIRST_H_STATE)));
    if (diffs.length) faults.push(`its ${lane.name} mirrors entered H off the server's tics (${diffs.join(", ")})`);
  }
  return faults;
}

// [Doruk-Aksoy] A loop mirror's laps against the server's (both on the server's tics) over the tics from `lo` to `hi`.
export function lapFaults(lane, laps, seen, lo, hi) {
  const inside = (t) => t >= lo && t <= hi;
  const diffs = ticDiffs(perTic(laps.filter(inside)), perTic(seen.filter(inside)));
  return diffs.length ? [`its ${lane.name} mirror's laps are off the server's (${diffs.join(", ")})`] : [];
}

// [Doruk-Aksoy] Each join lane's laps over the tics its mirror ran, less JOIN_EDGE at each end, where the log's own ends cut a lap.
export function joinFaults(runs, ids, text, offset) {
  return JOINS.flatMap((lane) => {
    const seen = runTics(runs, new Set([ids[lane.name]]), JOIN_E_STATE);
    const laps = logged(text, lapLog(lane)).map((t) => t + offset);
    if (!seen.length) return [`its ${lane.name} mirror ran no lap`];
    return lapFaults(lane, laps, seen, Math.min(...seen) + JOIN_EDGE, Math.min(Math.max(...seen), Math.max(...laps)) - JOIN_EDGE);
  });
}

// [Doruk-Aksoy] Each lane's net id on the server, a set of ids for a first-frame lane.
export function laneIds(rows) {
  const id = (cls) => (rows || []).find((r) => r.c === cls && r.netid)?.netid || 0;
  return Object.fromEntries([...[...CHAINS, ...LOOPS, ...JOINS].map((l) => [l.name, id(l.actor)]),
    ...FIRSTS.map((l) => [l.name, new Set((rows || []).filter((r) => r.c === l.actor && r.netid).map((r) => r.netid))])]);
}

// [Doruk-Aksoy] A config's first value of a per-client list such as its lag, as a number.
export const firstOf = (list) => Number(String(list ?? 0).split(",")[0]) || 0;

export async function judgeNetplay(set, label, { config = {} } = {}) {
  const sc = set.server.c;
  const from = new Map(set.clients.map((m) => [m, readEngineLog(m.inst).length]));
  for (const m of set.clients) await cap.exec(m.c, "fua_snap_debug_jumplog 1", { quietMs: 120 });
  const heard = cap.listen(sc);
  await cap.exec(sc, "puke 3", { quietMs: 100 });
  await cap.exec(sc, "puke 1", { quietMs: 100 });
  await cap.exec(sc, "puke 2", { quietMs: 100 });
  const ended = () => [...CHAINS, ...LOOPS].every((l) => logged(heard.text(), doneLog(l)).length)
    && FIRSTS.every((l) => logged(heard.text(), enterLog(l)).length === FIRST_COUNT);
  const end = LEAD_TICS + Math.max(ROUNDS * FRAMES.length, LOOP_TICS) + MORE;
  for (let t = 0; t < end && !ended(); t += 5) await cap.waitTics(sc, 5);
  await cap.waitTics(sc, 35);
  const text = heard.text();
  const serverRows = await actorRows(sc, { all: true });
  const ids = laneIds(serverRows);
  const faults = serverFaults(text, serverRows).map((f) => `${who(set.server)}: ${f}`);
  const offsets = [];
  for (const m of set.clients) {
    const runs = onceRuns(readEngineLog(m.inst).slice(from.get(m)));
    const offset = clockOffset(runs, ids, text);
    if (offset === null) {
      faults.push(`${who(m)}: its whole mirror ran no first frame, so no clock to judge by`);
      continue;
    }
    offsets.push(offset);
    faults.push(...clientFaults(await actorRows(m.c, { all: true }), runs, ids, text, offset).map((f) => `${who(m)}: ${f}`));
  }
  // [Doruk-Aksoy] With the lanes judged, each client's own sets, which must not reach what the server sends.
  for (const m of set.clients) {
    const at = readEngineLog(m.inst).length;
    await cap.exec(m.c, `puke ${REFUSE_SCRIPT}`, { quietMs: 200 });
    await cap.waitTics(sc, 10);
    faults.push(...refuseFaults(readEngineLog(m.inst).slice(at)).map((f) => `${who(m)}: ${f}`));
  }
  // [Doruk-Aksoy] A late joiner arrives with the join lanes mid-loop; every client's clock is the server's tic, so it shares their offset.
  const late = await addClient(set, { role: "latejoin", lag: firstOf(config.lag), loss: firstOf(config.loss) });
  from.set(late, readEngineLog(late.inst).length);
  await cap.exec(late.c, "fua_snap_debug_jumplog 1", { quietMs: 120 });
  await cap.waitTics(sc, JOIN_TICS);
  const lateText = heard.text();
  heard.off();
  await cap.exec(sc, "puke 4", { quietMs: 100 });
  if (!offsets.length) faults.push(`${who(late)}: no client gave a clock to judge it by`);
  else faults.push(...joinFaults(onceRuns(readEngineLog(late.inst).slice(from.get(late))), ids, lateText, offsets[0])
    .map((f) => `${who(late)}: ${f}`));
  // [Doruk-Aksoy] FUA_JUMPLOG=1 keeps each client's draw log for a look at a fault.
  if (process.env.FUA_JUMPLOG === "1")
    for (const [i, m] of set.clients.entries())
      fs.writeFileSync(path.join(os.tmpdir(), `fua-netsubtic-${label.replace(/\W+/g, "-")}-${i}.log`),
        `${jumpLines(readEngineLog(m.inst).slice(from.get(m))).join("\n")}\n`);
  return result(label, faults, "each client entered every chain frame once on its server tic, ran each lap on the server's tic, "
    + "entered each spawned actor's last frame on the server's tic, and a late joiner ran each lap of a loop it joined on the server's tic");
}

// [Doruk-Aksoy] Level 3 on a LAN, at 100 ms, at 100 ms losing 5% of packets each way, with packets held up to 40 ms more, and
// from a server that stalls 60 ms once a second, whose late tics reach a client together.
export const CONFIGS = [
  { name: "snap3", players: 1, observers: 1, serverCvars: { ...SNAP_SERVER_CVARS, fua_snap_nolegacy: 3 } },
  { name: "snap3ping100", players: 1, observers: 1, lag: "100,100", serverCvars: { ...SNAP_SERVER_CVARS, fua_snap_nolegacy: 3 } },
  { name: "snap3ping100loss5", players: 1, observers: 1, lag: "100,100", loss: "5,5", serverCvars: { ...SNAP_SERVER_CVARS, fua_snap_nolegacy: 3 } },
  { name: "snap3jitter", players: 1, observers: 1, jitter: "40,40", serverCvars: { ...SNAP_SERVER_CVARS, fua_snap_nolegacy: 3 } },
  { name: "snap3stall", players: 1, observers: 1, lag: "100,100", serverCvars: { ...SNAP_SERVER_CVARS, fua_snap_nolegacy: 3, fua_debug_server_stall_ms: 60 } },
];

runScenarioIfMain(import.meta.url, () => ({ name: "netsubtic", wad: buildSubticPk3(), maps: ["MAP01"], configs: CONFIGS, judgeNetplay }),
  compareNetplay);
