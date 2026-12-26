// [Kaori-Chani] A player stepped 20 units every 4 tics by SetActorPosition, which the smoothing
// draws as a glide over the 4 tics, made a spectator by the server and joined again four times:
// exit 0 when the observer's leave log has it last draw the player, each time it goes, within a
// unit of where the server last held it, as at level 3 a mirror vanished with the leave's arrival
// before reaching the step it was gliding to. And one running back and forth, who must be last
// drawn where they were told, not a step on from it.
//
// usage:  node scenarios/netleavehold.mjs
import { UdmfMap, wad, mapLumps, pk3 } from "../src/udmf.mjs";
import { ACSF, AcsScript, acsScripts, callFunc, PCD, SCRIPT } from "../src/acs.mjs";
import { runScenarioIfMain, compareNetplay } from "../src/template.mjs";
import * as cap from "../src/capture.mjs";
import { addPlayerStarts, who, result } from "../src/netacs.mjs";
import { SNAP_SERVER_CVARS, clientPlaying, joinGame, readEngineLog }
  from "../src/netplay.mjs";
import { scaled } from "../src/timeouts.mjs";

export const START_X = 128, START_Y = 256;
// [Kaori-Chani] The step and the tics between steps, a series the teleport rule leaves gliding.
export const STEP = 20, EVERY = 4;
// [Kaori-Chani] The script that has the player run instead, by velocity, RUN units a tic, RUN_TICS
// each way.
export const RUN_SCRIPT = 2, RUN = 16, RUN_TICS = 10;
// [Kaori-Chani] The leaves, the tics the player steps before each, and how far a drawn x may stand
// from the server's.
export const LEAVES = 4, STEP_TICS = 40, TOLERANCE = 1;
// [Kaori-Chani] A client sends no second join within three seconds of its last (cl_commands.cpp).
export const REJOIN_MS = 3500;
// [Kaori-Chani] Each leave is the server's, as a client's spectates count with its joins against
// sv_limitcommands' 8 in 60 seconds, which the set's own join and four of each pass.
export const LEAVE_COMMAND = "forcespec_idx";
const ROOM = { heightfloor: 0, heightceiling: 128, texturefloor: "FLOOR4_8",
  textureceiling: "CEIL3_5", lightlevel: 192 };

// [Kaori-Chani] ENTER: every EVERY tics, SetActorPosition(0, x + STEP, y, z, 0); or, once the run
// is puked, each tic SetActorVelocity(0, RUN one way or the other, 0, 0, false, false).
export function stepScript() {
  const s = new AcsScript();
  s.label("loop").emit(PCD.DELAYDIRECT, EVERY, PCD.PUSHMAPVAR, 0).jump(PCD.IFGOTO, "run").emit(
    PCD.PUSHNUMBER, 0, PCD.PUSHNUMBER, 0, PCD.GETACTORX, PCD.PUSHNUMBER, STEP * 65536, PCD.ADD,
    PCD.PUSHNUMBER, 0, PCD.GETACTORY, PCD.PUSHNUMBER, 0, PCD.GETACTORZ, PCD.PUSHNUMBER, 0,
    PCD.SETACTORPOSITION, PCD.DROP);
  s.jump(PCD.GOTO, "loop").label("run");
  for (const by of [RUN, -RUN]) {
    for (let k = 0; k < RUN_TICS; k++) {
      s.emit(...callFunc(ACSF.SetActorVelocity, [0, by * 65536, 0, 0, 0, 0]), PCD.DROP,
        PCD.DELAYDIRECT, 1);
    }
  }
  return s.jump(PCD.GOTO, "run").words(0);
}

export function buildLeaveHoldMap() {
  const m = new UdmfMap();
  m.room(0, 0, 2048, 512, ROOM, () => ({ side: { texturemiddle: "STARTAN2" } }));
  m.thing({ x: START_X, y: START_Y, angle: 0, type: 1 });
  addPlayerStarts(m, [[START_X, 64]]);
  return m;
}

export function buildLeaveHoldPk3() {
  const behavior = acsScripts([{ code: stepScript(), type: SCRIPT.ENTER, number: 1 },
    { code: [PCD.PUSHNUMBER, 1, PCD.ASSIGNMAPVAR, 0, PCD.TERMINATE], type: SCRIPT.CLOSED,
      number: RUN_SCRIPT }], []);
  return pk3([{ name: "maps/MAP01.wad",
    data: wad(mapLumps("MAP01", buildLeaveHoldMap(), { behavior })) }]);
}

// [Kaori-Chani] The calls the judge makes, which a test replaces.
export const LIVE = { sleep: cap.sleep, waitTics: cap.waitTics, joinGame,
  readLog: (m) => readEngineLog(m.inst) };

// [Kaori-Chani] The leave sent between reads in one write, which the bridge answers between two
// tics: the x, its speed and the id the server last held the player at, null where a tic split them
// or none left.
export async function leaveHeldAt(sc, player) {
  const [world, before, , after] = await Promise.all([
    sc.rpc("world.actors", { limit: 100000, players: true }), sc.rpc("net.state", {}),
    sc.rpc("console.exec", { text: `${LEAVE_COMMAND} ${player}` }), sc.rpc("net.state", {})]);
  const r = (world?.actors || []).find((a) => a.player === player);
  const oneTic = (typeof world?.tic === "number") && (world.tic === before?.gametic)
    && (world.tic === after?.gametic);
  return (oneTic && r && clientPlaying(before, player) && !clientPlaying(after, player))
    ? { x: r.x, v: r.vx, id: r.netid } : null;
}

// [Kaori-Chani] fua_csnap_leavelog's lines ending a mirror: a hold's end, a leave never held, and a
// drop, each giving the x it was last drawn at (ghostactor.cpp).
const END_LINES = [
  [/^leavelog: id (\d+) hold ends \((.+?)\) at tic .*, last drawn x (-?[\d.]+)$/, 2],
  [/^leavelog: id (\d+) leaves at tic .*, drawn x (-?[\d.]+): (never held)$/, 3],
  [/^leavelog: id (\d+) (.+?) at tic -?\d+: present \d, drawn x (-?[\d.]+),/, 2],
];

// [Kaori-Chani] Each end a log's leave log gives a mirror of an id in `ids`, in order: the way it
// went and the x it was last drawn at.
export function leaveEnds(text, ids) {
  const ends = [];
  for (const line of String(text ?? "").split(/\r?\n/)) {
    for (const [re, wayAt] of END_LINES) {
      const m = re.exec(line);
      if (!m) continue;
      const x = Number(m[(wayAt === 2) ? 3 : 2]);
      if (ids.has(Number(m[1]))) ends.push({ way: m[wayAt], x });
      break;
    }
  }
  return ends;
}

// [Kaori-Chani] The ends' ways counted, for the result line.
export function waysText(ends) {
  const counts = new Map();
  for (const e of ends) counts.set(e.way, (counts.get(e.way) || 0) + 1);
  return [...counts].map(([way, n]) => `${way} ${n}`).join(", ") || "none";
}

// [Kaori-Chani] What is wrong with the server's leaves: fewer than LEAVES, or one whose reads a tic
// split, so that where it left is unknown.
export function leaveFaults(finals) {
  if (finals.length < LEAVES)
    return [`the player left ${finals.length} times, not ${LEAVES}, so the fixture is invalid`];
  const split = finals.filter((x) => x === null).length;
  return split ? [`a tic split the server's reads around ${split} of ${LEAVES} leaves, so the `
    + "fixture is invalid"] : [];
}

// [Kaori-Chani] The leaves of a run at which the player wasn't running, so nothing was tested.
export function runFaults(finals) {
  const still = finals.filter((f) => !(Math.abs(f?.v) >= RUN / 2)).length;
  return still ? [`the player wasn't running at ${still} of ${finals.length} leaves, so the `
    + "fixture is invalid"] : [];
}

// [Kaori-Chani] What is wrong with where an observer's leave log ends say it last drew the player
// at each leave.
export function drawnFaults(finals, ends) {
  if (ends.length !== finals.length)
    return [`its leave log ended the player's mirror ${ends.length} times for ${finals.length} `
      + "leaves"];
  const short = ends.map((e, i) => ({ ...e, d: Math.abs(finals[i] - e.x) }))
    .filter((e) => e.d > TOLERANCE);
  return short.length ? [`last drew the player ${short.map((e) => `${e.d.toFixed(1)} (${e.way})`)
    .join(", ")} units from where it left, in ${short.length} of ${finals.length} leaves`] : [];
}

// [Kaori-Chani] Whether the server has the player playing, once a tic, into `out` until
// `stop.done`, marking it ended however it stops.
async function sampleServer(sc, player, stop, sleep, out) {
  let last = null;
  try {
    while (!stop.done) {
      const state = await sc.rpc("net.state", {});
      const t = state?.gametic;
      if ((typeof t === "number") && (t !== last)) {
        last = t;
        out.push({ playing: clientPlaying(state, player) });
      }
      await sleep(5);
    }
  } finally {
    out.ended = true;
  }
  return out;
}

// [Kaori-Chani] Until the server's newest sample has the player playing or not, so no leave or
// join falls between two samples unseen: false where the samples ended first.
export async function untilSampled(out, playing, sleep, timeoutMs, now = () => Date.now()) {
  const deadline = now() + timeoutMs;
  while ((out.length === 0) || (out[out.length - 1].playing !== playing)) {
    if (out.ended) return false;
    if (now() > deadline)
      throw new Error(`the server never sampled the player ${playing ? "playing" : "out"}`);
    await sleep(5);
  }
  return true;
}

export async function judgeNetplay(set, label, { calls = LIVE, config = {} } = {}) {
  const sc = set.server.c;
  const mover = set.clients.find((c) => c.role === "player");
  const observers = set.clients.filter((c) => c.role === "observer");
  // [Kaori-Chani] Each observer's log length as its leave log is turned on, as the log alone sees
  // the one frame a landed hold draws.
  const logFrom = [];
  for (const m of observers) {
    logFrom.push(calls.readLog(m).length);
    await m.c.rpc("console.exec", { text: "fua_csnap_leavelog 1" });
  }
  if (config.runs) await sc.rpc("console.exec", { text: `puke ${RUN_SCRIPT}` });
  await calls.waitTics(sc, STEP_TICS);
  const stop = { done: false };
  const served = [];
  // [Kaori-Chani] Settled from the start, so a read the harness's close rejects after a throw
  // below is handled and the lane fails alone.
  const reads = Promise.allSettled([sampleServer(sc, mover.player, stop, calls.sleep, served)]);
  const sampled = (playing) => untilSampled(served, playing, calls.sleep, scaled(20000));
  const finals = [];
  try {
    for (let k = 0; k < LEAVES; k++) {
      if (!(await sampled(true))) break;
      finals.push(await leaveHeldAt(sc, mover.player));
      if (!(await sampled(false))) break;
      await calls.sleep(REJOIN_MS);
      const { joined } = await calls.joinGame(mover, sc, { timeoutMs: scaled(20000) });
      if (!joined) throw new Error(`${who(mover)} never joined again after leave ${k + 1}`);
      await calls.waitTics(sc, STEP_TICS);
    }
  } finally {
    stop.done = true;
  }
  const settled = await reads;
  const dropped = settled.find((r) => r.status === "rejected");
  if (dropped) throw dropped.reason;
  const faults = [...leaveFaults(finals), ...(config.runs ? runFaults(finals) : [])]
    .map((f) => `${who(set.server)}: ${f}`);
  const ways = [];
  if (!faults.length) {
    const ids = new Set(finals.map((f) => f.id));
    observers.forEach((m, i) => {
      const ends = leaveEnds(calls.readLog(m).slice(logFrom[i]), ids);
      ways.push(`${who(m)} ${waysText(ends)}`);
      faults.push(...drawnFaults(finals.map((f) => f.x), ends).map((f) => `${who(m)}: ${f}`));
    });
  }
  return result(label, faults, `the observer last drew the player within ${TOLERANCE} unit of `
    + `where it left, at each of ${LEAVES} leaves${ways.length ? `; its leave log's ends: `
    + ways.join("; ") : ""}`);
}

const seats = { players: 1, observers: 1,
  serverCvars: { ...SNAP_SERVER_CVARS, fua_snap_nolegacy: 3 } };
export const CONFIGS = [{ name: "snap3", ...seats },
  { name: "snap3running", ...seats, runs: true }];

runScenarioIfMain(import.meta.url, () => ({ name: "netleavehold", wad: buildLeaveHoldPk3(),
  maps: ["MAP01"], configs: CONFIGS, judgeNetplay }), compareNetplay);
