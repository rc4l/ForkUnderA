// [Kaori-Chani] A player stepped 20 units every 4 tics by SetActorPosition, which the smoothing
// draws as a glide over the 4 tics, made a spectator by the server and joined again four times:
// exit 0 when the observer last draws the player, each time it goes, within a unit of where the
// server last held it, as at level 3 a mirror vanished with the leave's arrival before reaching
// the step it was gliding to, a legacy client the control.
//
// usage:  node scenarios/netleavehold.mjs
import { UdmfMap, wad, mapLumps, pk3 } from "../src/udmf.mjs";
import { AcsScript, acsScripts, PCD, SCRIPT } from "../src/acs.mjs";
import { runScenarioIfMain, compareNetplay } from "../src/template.mjs";
import * as cap from "../src/capture.mjs";
import { addPlayerStarts, who, result } from "../src/netacs.mjs";
import { SNAP_SERVER_CVARS, LEGACY_SERVER_CVARS, clientPlaying, joinGame }
  from "../src/netplay.mjs";
import { scaled } from "../src/timeouts.mjs";
import { snapshotDraws } from "./netovershoot.mjs";

export const START_X = 128, START_Y = 256;
// [Kaori-Chani] The step and the tics between steps, a series the teleport rule leaves gliding.
export const STEP = 20, EVERY = 4;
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

// [Kaori-Chani] ENTER: every EVERY tics, SetActorPosition(0, x + STEP, y, z, 0).
export function stepScript() {
  const s = new AcsScript();
  s.label("loop").emit(PCD.DELAYDIRECT, EVERY,
    PCD.PUSHNUMBER, 0, PCD.PUSHNUMBER, 0, PCD.GETACTORX, PCD.PUSHNUMBER, STEP * 65536, PCD.ADD,
    PCD.PUSHNUMBER, 0, PCD.GETACTORY, PCD.PUSHNUMBER, 0, PCD.GETACTORZ, PCD.PUSHNUMBER, 0,
    PCD.SETACTORPOSITION, PCD.DROP);
  s.jump(PCD.GOTO, "loop");
  return s.words(0);
}

export function buildLeaveHoldMap() {
  const m = new UdmfMap();
  m.room(0, 0, 2048, 512, ROOM, () => ({ side: { texturemiddle: "STARTAN2" } }));
  m.thing({ x: START_X, y: START_Y, angle: 0, type: 1 });
  addPlayerStarts(m, [[START_X, 64]]);
  return m;
}

export function buildLeaveHoldPk3() {
  const behavior = acsScripts([{ code: stepScript(), type: SCRIPT.ENTER, number: 1 }], []);
  return pk3([{ name: "maps/MAP01.wad",
    data: wad(mapLumps("MAP01", buildLeaveHoldMap(), { behavior })) }]);
}

// [Kaori-Chani] The stepped player's row in one read: its mirror where the snapshot draws one.
export function moverIn(rows, player, drawn) {
  return (rows || []).find((r) => (r.player === player) && (!drawn || r.mirror)) || null;
}

// [Kaori-Chani] The calls the judge makes, which a test replaces.
export const LIVE = { sleep: cap.sleep, waitTics: cap.waitTics, joinGame };

// [Kaori-Chani] The leave sent between reads in one write, which the bridge answers between two
// tics: the x the server last held the player at, or null where a tic split them or none left.
export async function leaveHeldAt(sc, player) {
  const [world, before, , after] = await Promise.all([
    sc.rpc("world.actors", { limit: 100000, players: true }), sc.rpc("net.state", {}),
    sc.rpc("console.exec", { text: `${LEAVE_COMMAND} ${player}` }), sc.rpc("net.state", {})]);
  const r = (world?.actors || []).find((a) => a.player === player);
  const oneTic = (typeof world?.tic === "number") && (world.tic === before?.gametic)
    && (world.tic === after?.gametic);
  return (oneTic && r && clientPlaying(before, player) && !clientPlaying(after, player))
    ? r.x : null;
}

// [Kaori-Chani] The x a machine last drew the player at before each time it stopped drawing it.
export function lastsOf(xs) {
  const lasts = [];
  for (let i = 1; i < xs.length; i++) {
    if ((xs[i - 1] !== null) && (xs[i] === null)) lasts.push(xs[i - 1]);
  }
  return lasts;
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

// [Kaori-Chani] What is wrong with where a machine last drew the player at each leave.
export function drawnFaults(finals, lasts) {
  if (lasts.length !== finals.length)
    return [`stopped drawing the player ${lasts.length} times for ${finals.length} leaves`];
  const short = finals.map((x, i) => Math.abs(x - lasts[i])).filter((d) => d > TOLERANCE);
  return short.length ? [`last drew the player ${short.map((d) => d.toFixed(1)).join(", ")} `
    + `units from where it left, in ${short.length} of ${finals.length} leaves`] : [];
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

// [Kaori-Chani] A machine's drawn x of the player as often as it answers, null while not drawn.
async function sampleDrawn(c, player, drawn, stop, sleep) {
  const out = [];
  while (!stop.done) {
    const reply = await c.rpc("world.actors", { limit: 100000, players: true, mirrors: true });
    const r = moverIn(reply?.actors, player, drawn);
    out.push(r ? r.x : null);
    await sleep(2);
  }
  return out;
}

export async function judgeNetplay(set, label, { config, calls = LIVE } = {}) {
  const drawn = snapshotDraws(config);
  const sc = set.server.c;
  const mover = set.clients.find((c) => c.role === "player");
  const observers = set.clients.filter((c) => c.role === "observer");
  await calls.waitTics(sc, STEP_TICS);
  const stop = { done: false };
  const served = [];
  // [Kaori-Chani] Settled from the start, so a read the harness's close rejects after a throw
  // below is handled and the lane fails alone.
  const reads = Promise.allSettled([sampleServer(sc, mover.player, stop, calls.sleep, served),
    ...observers.map((m) => sampleDrawn(m.c, mover.player, drawn, stop, calls.sleep))]);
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
  const seen = settled.slice(1).map((r) => r.value);
  const faults = leaveFaults(finals).map((f) => `${who(set.server)}: ${f}`);
  if (!faults.length && drawn) {
    observers.forEach((m, i) => faults.push(...drawnFaults(finals, lastsOf(seen[i]))
      .map((f) => `${who(m)}: ${f}`)));
  }
  return result(label, faults, `the observer last drew the player within ${TOLERANCE} unit of `
    + `where it left, at each of ${LEAVES} leaves`);
}

export const CONFIGS = [
  { name: "legacy", players: 1, observers: 1, serverCvars: LEGACY_SERVER_CVARS },
  { name: "snap3", players: 1, observers: 1,
    serverCvars: { ...SNAP_SERVER_CVARS, fua_snap_nolegacy: 3 } },
];

runScenarioIfMain(import.meta.url, () => ({ name: "netleavehold", wad: buildLeaveHoldPk3(),
  maps: ["MAP01"], configs: CONFIGS, judgeNetplay }), compareNetplay);
