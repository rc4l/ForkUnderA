// [Kaori-Chani] What an observer's client holds of another player's own actor, which its scripts
// and the watching camera read: exit 0 when a running, stopping, then crouching player has the
// server's speed, height and view height there, watched or not, a stop is a stop, and neither it
// nor the screen shows them a jittered link's uneven steps, nor stands them still over its gaps,
// nor draws them later than a tic on from the snapshots it has.
//
// usage:  node scenarios/netpawnfollow.mjs
import { UdmfMap, wad, mapLumps, pk3 } from "../src/udmf.mjs";
import { AcsScript, acsScripts, callFunc, PCD, SCRIPT, SCRIPTF } from "../src/acs.mjs";
import { SPECIAL } from "../src/doomnums.mjs";
import { runScenarioIfMain, compareNetplay } from "../src/template.mjs";
import * as cap from "../src/capture.mjs";
import { result, repliesEachTic } from "../src/netacs.mjs";
import { LEGACY_SERVER_CVARS, playsPlayers, readEngineLog, LEVEL2_SNAP_CVARS, SNAP_SERVER_CVARS }
  from "../src/netplay.mjs";

export const PLAYER_TID = 41, GET_VIEW_HEIGHT = 14, VIEW_SCRIPT = 2, TAG = "ZXVIEW ";
// [Kaori-Chani] The script that logs where it reads the player each tic, its tag, and its tics,
// past a run's reads.
export const SEE_SCRIPT = 3, SEE_TAG = "ZXSEE ", SEE_TICS = 110;
// [Kaori-Chani] DoomPlayer's own height and view height, which crouching scales alike.
export const HEIGHT = 56, VIEW_HEIGHT = 41;
export const LENGTH = 4096;
// [Kaori-Chani] The tics before a run's reads, and the tics each stage reads; the stop is read from
// the release, its last REST_READS tics after the server's player came to rest. A run on a link of
// JITTER_MS is read for longer, as its gaps are a few in a hundred tics.
export const LEAD_TICS = 35, RUN_READS = 40, STOP_READS = 90, REST_READS = 10, POSE_READS = 4;
export const GAP_READS = 80;
// [Kaori-Chani] A client's speed may sit a tic's friction and the wire's step off the server's, and
// a height half the wire's crouch step.
export const SPEED_SHARE = 0.15, SPEED_SLACK = 0.25, HEIGHT_SLACK = 1;
// [Kaori-Chani] A drawn step this far off the server's usual is uneven, past what whole-unit
// positions round by, and the share of them a watcher may be shown: more on a link of JITTER_MS,
// where legacy has shown 28% and a level 3 with no buffer 56% at least.
export const UNEVEN_BY = 2, MAX_UNEVEN = 0.25, MAX_JITTERED = 0.4;
// [Kaori-Chani] A drawn step under this share of the usual one stands still, and the share level 3
// may have of them at JITTER_MS: simulated, under 1% run on over a gap, 7% not, and legacy 6%.
export const STILL_SHARE = 0.1, MAX_STILL = 0.02;
// [Kaori-Chani] The tics past those waiting that level 3 may draw a run behind the newest snapshot
// (on its record it is half a tic), and how far off a script may read where a tic leaves them.
export const MOST_LATE = 0.1, MOST_SEEN_OFF = 2;
// [Kaori-Chani] The times a tic the screen's place is taken, between the frames either side, so a
// fast machine's figures and a slow one's compare; and a tic's length.
export const SAMPLES_A_TIC = 4, TIC_MS = 1000 / 35;

const fixed = (v) => v / 65536;
const invalid = (f) => `${f}, so the fixture is invalid`;

// [Kaori-Chani] An ENTER script's code, giving each player the TID `first` on by their number.
export const nameByNumber = (first) => [PCD.PUSHNUMBER, 0, PCD.PLAYERNUMBER, PCD.PUSHNUMBER, first,
  PCD.ADD, PCD.LSPEC1 + 1, SPECIAL.Thing_ChangeTID, PCD.TERMINATE];

// [Kaori-Chani] What is wrong where the player the scripts name first isn't the one judged.
export const numberFaults = (player) => (player.player === 0 ? []
  : [invalid(`the player is number ${player.player}, not the 0 the scripts name`)]);

// [Kaori-Chani] "ZXSEE <level time> <y>" each tic for SEE_TICS, the strings the map's own.
export const seeCode = (start) => new AcsScript().label("tic").emit(PCD.BEGINPRINT,
  PCD.PUSHNUMBER, 1, PCD.PRINTSTRING, PCD.TIMER, PCD.PRINTNUMBER, PCD.PUSHNUMBER, 2,
  PCD.PRINTSTRING, PCD.PUSHNUMBER, PLAYER_TID, PCD.GETACTORY, PCD.PRINTNUMBER, PCD.ENDLOG,
  PCD.DELAYDIRECT, 1, PCD.INCSCRIPTVAR, 0, PCD.PUSHSCRIPTVAR, 0, PCD.PUSHNUMBER, SEE_TICS, PCD.LT)
  .jump(PCD.IFGOTO, "tic").emit(PCD.TERMINATE).words(start);

export function buildPawnFollowPk3() {
  const m = new UdmfMap();
  m.room(0, 0, 512, LENGTH, { heightfloor: 0, heightceiling: 256, texturefloor: "FLOOR4_8",
    textureceiling: "CEIL3_5", lightlevel: 192 }, () => ({ side: { texturemiddle: "STARTAN2" } }));
  m.thing({ x: 192, y: 64, angle: 90, type: 1 });
  m.thing({ x: 320, y: 64, angle: 90, type: 2 });
  // [Kaori-Chani] Script 1 names each player by their number, the observer being one, and 2, on
  // the client that pukes it, logs the view height it reads by player 0's name; 3 their place.
  const scripts = [
    { number: 1, type: SCRIPT.ENTER,
      code: nameByNumber(PLAYER_TID) },
    { number: VIEW_SCRIPT, type: SCRIPT.CLOSED, flags: SCRIPTF.CLIENTSIDE | SCRIPTF.NET,
      code: [PCD.BEGINPRINT, PCD.PUSHNUMBER, 0, PCD.PRINTSTRING,
        ...callFunc(GET_VIEW_HEIGHT, [PLAYER_TID]), PCD.PRINTNUMBER, PCD.ENDLOG, PCD.TERMINATE] },
    { number: SEE_SCRIPT, type: SCRIPT.CLOSED, flags: SCRIPTF.CLIENTSIDE | SCRIPTF.NET,
      code: seeCode },
  ];
  return pk3([{ name: "maps/MAP01.wad",
    data: wad(mapLumps("MAP01", m,
      { behavior: acsScripts(scripts, [TAG, SEE_TAG, " "]) })) }]);
}

// [Kaori-Chani] The view height a puke logged, or null.
export function viewOf(text) {
  const m = new RegExp(`${TAG}(-?\\d+)`).exec(String(text));
  return m ? fixed(Number(m[1])) : null;
}

// [Kaori-Chani] The player's own actor on each tic read, never its mirror, with whether one stood,
// when the tic first answered and the level time it left.
export function pawnsOf(reads, player) {
  return reads.flatMap(({ tic, ms, replies: [reply, state] }) => {
    const mine = (reply?.actors || []).filter((r) => r.player === player);
    const pawn = mine.find((r) => !r.mirror);
    return pawn ? [{ tic, ms, time: state?.leveltime, x: pawn.x, y: pawn.y, px: pawn.px,
      py: pawn.py, hgt: pawn.hgt, v: [pawn.vx, pawn.vy, pawn.vz],
      mirror: mine.some((r) => r.mirror) }] : [];
  });
}

export function median(v) {
  const s = [...v].sort((a, b) => a - b);
  return s.length ? s[Math.floor(s.length / 2)] : 0;
}

const speedOf = (p) => Math.hypot(p.v[0], p.v[1]);

// [Kaori-Chani] The steps north between tics read in a row, those off `usual`, those back south,
// and the tics a frame's blend didn't start from where the last one ended.
export function stepFigures(pawns, usual) {
  const f = { steps: 0, uneven: 0, back: 0, broken: 0 };
  for (let i = 1; i < pawns.length; i++) {
    const was = pawns[i - 1], p = pawns[i];
    if (p.tic - was.tic !== 1) continue;
    const step = p.y - was.y;
    f.steps++;
    if (Math.abs(step - usual) > UNEVEN_BY) f.uneven++;
    if (step < -0.01) f.back++;
    if (Math.hypot(p.px - was.x, p.py - was.y) > 0.01) f.broken++;
  }
  return f;
}

// [Kaori-Chani] Where `rows`, { t, y } in order, stand at `t`, or null past them or in a gap over a
// tic long.
export function placeAt(rows, t) {
  const i = rows.findIndex((r) => r.t > t);
  if (i < 1 || rows[i].t - rows[i - 1].t > 1) return null;
  const [a, b] = [rows[i - 1], rows[i]];
  return a.y + (b.y - a.y) * (t - a.t) / (b.t - a.t);
}

// [Kaori-Chani] How many tics the observer's count is ahead of the server's at one moment.
export function ticsAhead(server, observer) {
  const [s, o] = [server, observer].map((pawns) => median(pawns.map((p) => p.tic - p.ms / TIC_MS)));
  return o - s;
}

// [Kaori-Chani] The server's tic, with its fraction, on which its player stood at `y` running
// north, or null for a place it wasn't read about.
export function ticOfPlace(server, y) {
  const i = server.findIndex((p) => p.y > y);
  if (i < 1) return null;
  const [a, b] = [server[i - 1], server[i]];
  return a.tic + (b.tic - a.tic) * (y - a.y) / (b.y - a.y);
}

// [Kaori-Chani] The tics behind the newest snapshot a run's frames drew at a tic's middle, and
// those waiting, neither moved by when in the client's tic packets come; null with none.
export function lateFigures(frames, usual) {
  const told = frames.filter((f) => f.waits >= 0);
  if (!told.length || !(usual > 0)) return null;
  const mean = (of) => told.reduce((sum, f) => sum + of(f), 0) / told.length;
  return { late: mean((f) => (f.ny - f.y) / usual + (f.t - Math.floor(f.t)) - 0.5),
    waits: mean((f) => f.waits) };
}

// [Kaori-Chani] How far short of where a tic left the player's actor a script read it, at the
// median, the script's level time being one less than the tic's; null for no tic with both.
export function seenOff(text, pawns) {
  const seen = new Map([...String(text).matchAll(new RegExp(`${SEE_TAG}(\\d+) (-?\\d+)`, "g"))]
    .map((m) => [Number(m[1]), fixed(Number(m[2]))]));
  const off = pawns.filter((p) => seen.has(p.time - 1)).map((p) => p.y - seen.get(p.time - 1));
  return off.length ? median(off) : null;
}

// [Kaori-Chani] A run as the frames that drew it showed it: its steps a quarter tic, those off the
// server's `usual` one or hardly moving, the frames that went back, and the tics behind the server.
export function drawnFigures(frames, server, observer) {
  const usual = stepOf(server), ahead = ticsAhead(server, observer);
  const f = { frames: frames.length, steps: 0, uneven: 0, still: 0, back: 0, behind: null,
    told: lateFigures(frames, usual) };
  // [Kaori-Chani] A frame no later than the one before it has no place of its own in time.
  const rows = [];
  for (const [i, r] of frames.entries()) {
    if (i > 0 && r.y < frames[i - 1].y - 0.01) f.back++;
    if (!rows.length || r.t > rows.at(-1).t) rows.push(r);
  }
  const behind = [];
  let was = null;
  const first = Math.ceil((rows[0]?.t ?? 0) * SAMPLES_A_TIC);
  for (let q = first; q / SAMPLES_A_TIC < rows.at(-1)?.t; q++) {
    const y = placeAt(rows, q / SAMPLES_A_TIC);
    if (y !== null && was !== null) {
      const step = (y - was) * SAMPLES_A_TIC;
      f.steps++;
      if (Math.abs(step - usual) > UNEVEN_BY) f.uneven++;
      if (step < usual * STILL_SHARE) f.still++;
    }
    was = y;
    const tic = y === null ? null : ticOfPlace(server, y);
    if (tic !== null) behind.push(q / SAMPLES_A_TIC - ahead - tic);
  }
  if (behind.length) f.behind = behind.reduce((a, b) => a + b, 0) / behind.length;
  return f;
}

// [Kaori-Chani] What is wrong with a run as the screen had it.
export function drawnFaults(f, most = MAX_UNEVEN) {
  if (f.steps === 0) return [invalid(`the screen's steps went unread, ${f.frames} frames`)];
  return (f.uneven > f.steps * most)
    ? [`running, ${f.uneven} of ${f.steps} steps on the screen are uneven`] : [];
}

// [Kaori-Chani] What is wrong with how many steps, of all a machine's runs, stood still.
export function stillFaults({ still, steps }, most) {
  return (still > steps * most)
    ? [`running, they stood still on ${still} of ${steps} steps on the screen`] : [];
}

const toldText = (told) => (told ? `${told.late.toFixed(2)} behind the newest snapshot with `
  + `${told.waits.toFixed(2)} waiting, ` : "");
export const drawnText = (f) => (f.steps === 0
  ? `the screen's steps went unread, ${f.frames} frames`
  : `the screen's steps ran ${f.uneven}/${f.steps} uneven, ${f.still} still, ${f.back} back, `
    + `${f.behind === null ? "?" : f.behind.toFixed(2)} tics behind the server, `
    + `${toldText(f.told)}over ${f.frames} frames`);

// [Kaori-Chani] A run's faults, and the server's usual speed: the pawn's speed there, and the
// steps it was drawn by where a watcher sees them.
export function runFaults(server, observer, most = MAX_UNEVEN) {
  const want = median(server.map(speedOf)), got = median(observer.map(speedOf));
  if (server.length < RUN_READS / 2)
    return [invalid(`the server was read on ${server.length} tics`)];
  if (observer.length < RUN_READS / 2)
    return [invalid(`the observer was read on ${observer.length} tics`)];
  if (want < 4) return [invalid(`the server's player ran at ${want.toFixed(2)}`)];
  const faults = [];
  if (Math.abs(got - want) > want * SPEED_SHARE + SPEED_SLACK)
    faults.push(`running, the pawn's speed is ${got.toFixed(2)}, the server's ${want.toFixed(2)}`);
  const f = stepFigures(observer, stepOf(server));
  if (f.uneven > f.steps * most)
    faults.push(`running, ${f.uneven} of ${f.steps} drawn steps are uneven`);
  return faults;
}

// [Kaori-Chani] The server's usual step a tic.
export const stepOf = (pawns) => median(pawns.slice(1).map((p, i) =>
  (p.y - pawns[i].y) / (p.tic - pawns[i].tic)));

// [Kaori-Chani] A stop's faults, over the last tics read: no speed at all, and no step.
export function stopFaults(server, observer) {
  const [s, o] = [server, observer].map((p) => p.slice(-REST_READS));
  if (s.length < REST_READS || o.length < REST_READS)
    return [invalid(`the stop was read on ${s.length} and ${o.length} tics`)];
  if (s.some((p) => p.v.some((v) => v !== 0)))
    return [invalid("the server's player never stopped")];
  const faults = [];
  const moving = o.filter((p) => p.v.some((v) => v !== 0));
  if (moving.length)
    faults.push(`stopped, the pawn still has speed ${speedOf(moving.at(-1)).toFixed(3)}`);
  if (o.some((p) => p.x !== o[0].x || p.y !== o[0].y)) faults.push("stopped, the pawn still moves");
  return faults;
}

// [Kaori-Chani] A crouch's or a stand's faults, `scale` the share of its height the player keeps.
export function poseFaults(name, scale, server, observer, view) {
  const want = server.at(-1)?.hgt, got = observer.at(-1)?.hgt;
  if (want === undefined || got === undefined) return [invalid(`${name}, the player wasn't read`)];
  if (Math.abs(want - HEIGHT * scale) > 0.01)
    return [invalid(`${name}, the server's player is ${want} high`)];
  const faults = [];
  if (Math.abs(got - want) > HEIGHT_SLACK)
    faults.push(`${name}, the pawn is ${got.toFixed(2)} high, the server's ${want}`);
  if (view === null) faults.push(`${name}, the script logged no view height`);
  else if (Math.abs(view - VIEW_HEIGHT * scale) > HEIGHT_SLACK)
    faults.push(`${name}, a script reads the view height ${view.toFixed(2)}, not `
      + `${VIEW_HEIGHT * scale}`);
  return faults;
}

export const stepText = (f) => `${f.uneven}/${f.steps} uneven, ${f.back} back, ${f.broken} broken`;

// [Kaori-Chani] What is wrong with how late level 3 drew a run, and with where a script read them,
// which legacy meets but isn't judged by.
export function leadFaults(told, off) {
  const faults = [];
  if (!told) faults.push(invalid("no frame told the newest snapshot's place"));
  else if (told.late > told.waits + MOST_LATE) {
    faults.push(`running, they are drawn ${told.late.toFixed(2)} tics behind the newest snapshot `
      + `with ${told.waits.toFixed(2)} waiting`);
  }
  if (off === null) faults.push(invalid("no script read the player on a tic of the run"));
  else if (Math.abs(off) > MOST_SEEN_OFF) {
    faults.push(`running, a script reads them ${off.toFixed(2)} units behind where its tic leaves `
      + "them");
  }
  return faults;
}

export async function judgeNetplay(set, label, { config }, deps = {}) {
  const { exec = cap.exec, send = cap.send, waitTics = cap.waitTics,
    readEachTic = repliesEachTic,
    takeShown = (c, who) => c.rpc("player.shown", { player: who }),
    readLog = (m) => readEngineLog(m.inst) } = deps;
  const sc = set.server.c;
  const player = set.clients.find((m) => m.role === "player");
  const observer = set.clients.find((m) => m.role === "observer");
  const played = playsPlayers(config), most = config.mostUneven ?? MAX_UNEVEN;
  const faults = numberFaults(player), lines = [];
  const both = { still: 0, steps: 0 };
  const read = async (tics) => (await Promise.all([sc, observer.c].map((c) =>
    readEachTic(c, tics, [["world.actors", { players: true, mirrors: true }], ["sim.tic", {}]]))))
    .map((reads) => pawnsOf(reads, player.player));
  const key = (name) => exec(player.c, name, { quietMs: 60 });
  const viewHeight = async () => viewOf(await exec(observer.c, `puke ${VIEW_SCRIPT}`));
  await waitTics(sc, LEAD_TICS);
  for (const watched of [false, true]) {
    const say = (list) => faults.push(...list.map((f) =>
      `${watched ? "watched" : "not watched"}: ${f}`));
    if (watched) {
      await exec(observer.c, "spynext");
      await waitTics(sc, LEAD_TICS);
    }
    await key("+forward");
    await waitTics(sc, LEAD_TICS);
    const logFrom = readLog(observer).length;
    // [Kaori-Chani] Sent, not awaited, as it prints each tic and an exec waits for the quiet after.
    await send(observer.c, `puke ${SEE_SCRIPT}`);
    // [Kaori-Chani] The first take starts the frames being kept, the second has the run's.
    await takeShown(observer.c, player.player);
    const run = await read(config.runReads ?? RUN_READS);
    const shown = await takeShown(observer.c, player.player);
    // [Kaori-Chani] A client keeps a mirror of every player but the one it watches.
    if (played && run[1].some((p) => p.mirror === watched))
      say([invalid(watched ? "the observer isn't watching the player" : "it drew no mirror")]);
    const drawn = drawnFigures(shown.frames, ...run);
    both.still += drawn.still;
    both.steps += drawn.steps;
    say([...runFaults(...run, most), ...drawnFaults(drawn, most)]);
    await key("-forward");
    const stop = await read(STOP_READS);
    say(stopFaults(...stop));
    const usual = stepOf(run[0]);
    lines.push(`${watched ? "watched" : "not watched"} the pawn's steps ran `
      + `${stepText(stepFigures(run[1], usual))}, and ${stepFigures(stop[1], usual).back} back `
      + "at the stop");
    lines.push(`${watched ? "watched" : "not watched"} `
      + drawnText(drawn)
      + (shown.lost ? `, ${shown.lost} more not kept` : ""));
    const off = seenOff(readLog(observer).slice(logFrom), run[1]);
    if (played) say(leadFaults(drawn.told, off));
    lines.push(`${watched ? "watched" : "not watched"} a script read the pawn `
      + (off === null ? "on no tic" : `${off.toFixed(2)} units behind where its tic left it`));
    for (const [name, keys, scale] of [["crouched", "+crouch", 0.5], ["standing", "-crouch", 1]]) {
      await key(keys);
      await waitTics(sc, LEAD_TICS);
      say(poseFaults(name, scale, ...await read(POSE_READS), await viewHeight()));
    }
  }
  if (played && config.mostStill !== undefined) faults.push(...stillFaults(both, config.mostStill));
  lines.push(`over both runs ${both.still} of ${both.steps} steps on the screen stood still`);
  const r = result(label, faults, "the pawn runs, stops and crouches as the server's does");
  return { ...r, line: `${r.line}; ${lines.join("; ")}` };
}

// [Kaori-Chani] Legacy, whose MovePlayer sets all of it and whose buffer evens every player's
// steps, is the control; both on a LAN and with the observer's link jittered, a little and a lot.
export const JITTER_MS = 60, MILD_JITTER_MS = 20;
const seats = { players: 1, observers: 1, clientCvars: { cl_run: 0 } };
const jittered = { jitter: `0,${JITTER_MS}`, mostUneven: MAX_JITTERED, mostStill: MAX_STILL,
  runReads: GAP_READS };
const level3Cvars = { ...SNAP_SERVER_CVARS, fua_snap_nolegacy: 3 };
export const CONFIGS = [
  { name: "legacy", ...seats, serverCvars: LEGACY_SERVER_CVARS },
  { name: "legacyjitter", ...seats, ...jittered, serverCvars: LEGACY_SERVER_CVARS },
  { name: "legacymild", ...seats, jitter: `0,${MILD_JITTER_MS}`, serverCvars: LEGACY_SERVER_CVARS },
  { name: "level2", ...seats, serverCvars: LEVEL2_SNAP_CVARS },
  { name: "level2jitter", ...seats, ...jittered, serverCvars: LEVEL2_SNAP_CVARS },
  { name: "level2mild", ...seats, jitter: `0,${MILD_JITTER_MS}`, serverCvars: LEVEL2_SNAP_CVARS },
  { name: "snap3", ...seats, serverCvars: level3Cvars },
  { name: "snap3jitter", ...seats, ...jittered, serverCvars: level3Cvars },
  { name: "snap3mild", ...seats, jitter: `0,${MILD_JITTER_MS}`, serverCvars: level3Cvars },
];

runScenarioIfMain(import.meta.url, () => ({ name: "netpawnfollow", wad: buildPawnFollowPk3(),
  maps: ["MAP01"], configs: CONFIGS, judgeNetplay }), compareNetplay);
