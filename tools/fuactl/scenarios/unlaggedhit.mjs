// [rc4l] A cooperative game with friendly fire where one player fires a pistol at others moving
// along its aim while an observer watches beside it: exit 0 when, shot for shot, the server's
// unlagged put them within OFFSET_BAR units of where the shooter's client held them, and the
// observer holds the health of whoever was aimed at as the server does, on loopback and at 100 ms
// of ping.
// [Kaori-Chani] On the legacy commands and at level 3, inline and on the game thread, and with a
// jittered link whose move commands land two to a tic. The shooter stands between two movers and
// fires at each in turn, and at level 3 both are held to the bar on every shot, whoever it is aimed
// at: the target, running up and down the line of fire, and a second player a script steps so that
// they start from rest each time, drawn up to four tics behind the runner, so one tic can't suit
// both. Legacy under jitter is only reported, to compare.
//
// usage:  node scenarios/unlaggedhit.mjs
import { UdmfMap, wad, mapLumps } from "../src/udmf.mjs";
import { ACSF, acsScripts, callFunc, PCD, SCRIPT } from "../src/acs.mjs";
import { SPECIAL } from "../src/doomnums.mjs";
import { runScenarioIfMain, compareNetplay } from "../src/template.mjs";
import { parseConsoleJson } from "../src/telemetry.mjs";
import * as cap from "../src/capture.mjs";
import { LEGACY_SERVER_CVARS, SNAP_SERVER_CVARS } from "../src/netplay.mjs";

// [rc4l] Map units a shot's target may sit apart between the server's rewind and the shooter's client; set from the measured baseline.
export const OFFSET_BAR = 2;
// [rc4l] Shots each side may count apart and still be matched one by one.
export const COUNT_SLACK = 2;

// [Kaori-Chani] The room, the shooter's start on its middle line facing east, and the movers' on it
// to each side, with room for a run away from the shooter.
export const ROOM = [1600, 512], SHOOTER_X = 800, TARGET_X = 1056, SECOND_X = 544, LINE_Y = 256;
// [Kaori-Chani] The second player's steps, STEP units every EVERY tics, STEPS one way and then the
// other: rests a client draws as four tics' motion, each move within the four that make a series
// (SNAP_TELEPORT_SERIES_TICS), and slower than the runner, whose tic one for both would be.
export const STEP = 6, EVERY = 4, STEPS = 8;
// [Kaori-Chani] The second player's number, their TID (FIRST_TID on from it), and the script puked.
export const SECOND_PLAYER = 2, FIRST_TID = 41, STEP_SCRIPT = 2;
const STRINGS = ["DONTTHRUST"];

// [Kaori-Chani] SetActorPosition(tid, x + by, y, z, 0), then the wait.
const stepBy = (tid, by) => [PCD.PUSHNUMBER, tid, PCD.PUSHNUMBER, tid, PCD.GETACTORX,
  PCD.PUSHNUMBER, by * 65536, PCD.ADD, PCD.PUSHNUMBER, tid, PCD.GETACTORY, PCD.PUSHNUMBER, tid,
  PCD.GETACTORZ, PCD.PUSHNUMBER, 0, PCD.SETACTORPOSITION, PCD.DROP, PCD.DELAYDIRECT, EVERY];

// [Kaori-Chani] Each player's TID as they enter, and no push from a hit, which would have the
// second player glide between steps; and the steps, without end, by whoever holds `tid`.
export const scriptsFor = (tid = FIRST_TID + SECOND_PLAYER) => [
  { number: 1, type: SCRIPT.ENTER, code: [PCD.PUSHNUMBER, 0, PCD.PLAYERNUMBER, PCD.PUSHNUMBER,
    FIRST_TID, PCD.ADD, PCD.LSPEC1 + 1, SPECIAL.Thing_ChangeTID,
    ...callFunc(ACSF.SetActorFlag, [0, STRINGS.indexOf("DONTTHRUST"), 1]), PCD.DROP,
    PCD.TERMINATE] },
  { number: STEP_SCRIPT, type: SCRIPT.CLOSED, code: (start) => [
    ...[STEP, -STEP].flatMap((by) => Array.from({ length: STEPS }, () => stepBy(tid, by)).flat()),
    PCD.GOTO, 8 + 4 * start, PCD.TERMINATE] }];

// [rc4l] A long room: the shooter's start facing east at the target's, and the observer's beside
// the shooter out of the line of fire.
// [Kaori-Chani] The movers face across the line, the target south and the second player north, so
// each's strafe left is a run away from the shooter.
export function buildUnlaggedHitWad(scripts = scriptsFor()) {
  const m = new UdmfMap();
  m.room(0, 0, ...ROOM, { heightfloor: 0, heightceiling: 256, texturefloor: "FLOOR4_8",
    textureceiling: "CEIL3_5", lightlevel: 192 },
  () => ({ side: { texturemiddle: "STARTAN2" } }));
  m.thing({ x: SHOOTER_X, y: LINE_Y, angle: 0, type: 1 });
  m.thing({ x: TARGET_X, y: LINE_Y, angle: 270, type: 2 });
  m.thing({ x: SECOND_X, y: LINE_Y, angle: 90, type: 3 });
  m.thing({ x: SHOOTER_X, y: 64, angle: 90, type: 4 });
  return wad(mapLumps("MAP01", m, { behavior: acsScripts(scripts, STRINGS) }));
}

const median = (xs) => { const s = [...xs].sort((a, b) => a - b); return s.length ? s[Math.floor(s.length / 2)] : NaN; };
const quantile = (xs, q) => { const s = [...xs].sort((a, b) => a - b); return s.length ? s[Math.min(s.length - 1, Math.floor(q * s.length))] : NaN; };

// [rc4l] Each shot matched by number: the target's distance between the server's rewound place and the shooter's client's, and between its present place and the client's.
export function shotOffsets(serverReport, clientReport, target) {
  const byN = new Map((clientReport?.shots || []).map((s) => [s.n, s]));
  const out = [];
  for (const s of serverReport?.shots || []) {
    const c = byN.get(s.n);
    const a = (s.players || []).find((p) => p.p === target), b = (c?.players || []).find((p) => p.p === target);
    if (!a || !b) continue;
    out.push({ n: s.n, rewound: Math.hypot(a.x - b.x, a.y - b.y, a.z - b.z),
      present: Math.hypot(a.px - b.x, a.py - b.y, a.pz - b.z),
      back: s.tic - (a.drawn ?? s.drawn ?? s.rewind), hit: s.hit === target, angle: s.angle });
  }
  return out;
}

// [Kaori-Chani] The two aims, by who is aimed at, the way the shooter faces and how far off it a
// shot may leave: past a refire's 5.6 degrees, short of the other way.
export const TARGET = "the target", SECOND = "the second player";
export const AIMS = [{ who: TARGET, yaw: 0 }, { who: SECOND, yaw: 180 }];
export const AIM_SLACK = 12;

const figuresOf = (offsets) => {
  const xs = offsets.map((o) => o.rewound);
  return { p50: median(xs), p90: quantile(xs, 0.9), max: Math.max(...xs, 0) };
};
const said = ({ p50, p90, max }) =>
  `p50 ${p50.toFixed(2)} p90 ${p90.toFixed(2)} max ${max.toFixed(2)}`;

// [rc4l] The faults and figures of one aim's shots: the shots matched, each side's shot count, and
// whether the observer agrees with the server on the health of whoever was aimed at.
// [Kaori-Chani] At level 3 every shot is held to the bar for both players, the one aimed at and the
// `other`; legacy, the control, tells whole tics, so only its target's median is, and the rest is
// reported. `drawn` is the shooter's fua_csnap_drawn line.
export function judgeAim({ who, yaw, offsets, others, serverShots, clientShots,
  observerHealth, serverHealth, drawn = "" }, level3 = true) {
  const faults = [];
  if (offsets.length < 4) {
    faults.push(`only ${offsets.length} shots at ${who} matched (server ${serverShots}, client `
      + `${clientShots})`);
  }
  if (Math.abs(serverShots - clientShots) > COUNT_SLACK) {
    faults.push(`the server counted ${serverShots} shots at ${who} and the shooter ${clientShots}`);
  }
  const astray = offsets.filter((o) =>
    Math.abs(((o.angle - yaw + 540) % 360) - 180) > AIM_SLACK).length;
  if (astray) faults.push(`${astray} of the shots at ${who} left another way`);
  const other = (who === TARGET) ? SECOND : TARGET;
  const f = figuresOf(offsets), o = figuresOf(others);
  if (!level3 && (who === TARGET) && !(f.p50 <= OFFSET_BAR)) {
    faults.push(`${who}, aimed at, sat ${f.p50.toFixed(1)} units (median) from where the shooter `
      + `held them, past ${OFFSET_BAR}`);
  }
  const held = [[`${who}, aimed at,`, offsets], [`${other}, not aimed at,`, others]];
  for (const [name, shots] of level3 ? held : []) {
    const past = shots.filter((s) => !(s.rewound <= OFFSET_BAR)).length;
    if (past) {
      faults.push(`${name} sat past ${OFFSET_BAR} units from where the shooter held them on `
        + `${past} of ${shots.length} shots, ${figuresOf(shots).max.toFixed(1)} at most`);
    }
  }
  if (others.length !== offsets.length) {
    faults.push(`${others.length} of the ${offsets.length} shots at ${who} found ${other}`);
  }
  if (observerHealth !== serverHealth) {
    faults.push(`the observer holds ${who} at ${observerHealth} health, the server at `
      + `${serverHealth}`);
  }
  const back = Number(median(offsets.map((o) => o.back)).toFixed(2));
  const present = median(offsets.map((o) => o.present));
  const figures = `at ${who} ${offsets.length} shots, ${offsets.filter((o) => o.hit).length} hits, `
    + `rewound offset ${said(f)}, unrewound p50 ${present.toFixed(2)}, rewind ${back} tics, the `
    + `other's ${said(o)}${drawn ? `, ${drawn}` : ""}`;
  return { faults, figures };
}

// [Kaori-Chani] The verdict from both aims; `extra` is what the machines themselves got wrong, and
// with `judged` false what's wrong is said without failing.
export function judgeUnlagged(label, { aims, level3 = true, extra = [], judged: judges = true }) {
  const judged = aims.map((aim) => judgeAim(aim, level3));
  const faults = [...extra, ...judged.flatMap((j) => j.faults)];
  const figures = judged.map((j) => j.figures).join("; ");
  if (!judges) {
    const wrong = faults.length ? ` (${faults.join("; ")})` : "";
    return { line: `PASS ${label}, reported only${wrong}: ${figures}`, failed: 0 };
  }
  return faults.length ? { line: `FAIL ${label}: ${faults.join("; ")} (${figures})`, failed: 1 }
    : { line: `PASS ${label}: ${figures}`, failed: 0 };
}

// [rc4l] A side's shots from fua_unlagged_report's JSON, or none.
const report = async (c) => {
  const j = parseConsoleJson(await cap.exec(c, "fua_unlagged_report", cap.SLOW_COMMAND));
  return j && Array.isArray(j.shots) ? j : { shots: [] };
};

// [Kaori-Chani] What a mover does in a quarter second, by its number: the target never rests, a
// second each way, and a second player who strafes rests a quarter in four.
export function strafeAt(quarter, rests) {
  if (rests && (quarter % 4 === 0)) return null;
  return Math.floor(quarter / 4) % 2 ? "moveright" : "moveleft";
}

// [rc4l] The target strafes one way then the other while the shooter fires, a second each way, for
// seconds.
// [Kaori-Chani] And so does each of `strafers`, { c, rests }.
async function strafeAndFire(shooter, strafers, seconds) {
  await cap.exec(shooter, "+attack", { quietMs: 40 });
  const movers = strafers.map((s) => ({ ...s, now: null }));
  const turn = async (m, want) => {
    if (m.now === want) return;
    const texts = [...(m.now ? [`-${m.now}`] : []), ...(want ? [`+${want}`] : [])];
    m.now = want;
    for (const text of texts) await cap.exec(m.c, text, { quietMs: 10 });
  };
  try {
    for (let q = 0; q < seconds * 4; q++) {
      const until = Date.now() + 250;
      await Promise.all(movers.map((m) => turn(m, strafeAt(q, m.rests))));
      await cap.sleep(Math.max(0, until - Date.now()));
    }
    await Promise.all(movers.map((m) => turn(m, null)));
  } finally {
    await cap.exec(shooter, "-attack", { quietMs: 40 });
  }
}

// [Kaori-Chani] The tics fua_gamethread_report has a machine running on its game thread, or null.
export function threadedTics(text) {
  const m = /game thread: (\d+) tics/.exec(String(text ?? ""));
  return m ? Number(m[1]) : null;
}

// [Kaori-Chani] What a config asks of the machines that they didn't do: tics on the shooter's game
// thread, or none, and two moves in one of the server's tics.
export function machineFaults({ threaded = false, secondMoves = false }, tics, moves) {
  const faults = [];
  if (threaded && !(tics > 0)) faults.push("the shooter's client ran no tic on its game thread");
  if (!threaded && (tics > 0)) {
    faults.push(`the shooter's client ran ${tics} tics on its game thread, for an inline config`);
  }
  if (secondMoves && !(moves > 0)) faults.push("no two move commands landed in one tic");
  return faults;
}

// [Kaori-Chani] The line fua_csnap_drawn prints, on how the shooter's fills drew the players.
export function drawnLine(text) {
  return /drawn players: .*/.exec(String(text ?? ""))?.[0].trim() ?? "";
}

export const threadedOf = async (c) =>
  threadedTics(await cap.exec(c, "fua_gamethread_report", { maxMs: 6000 }));

// [Kaori-Chani] One aim's fire and what both sides make of it, `aimed` and `other` the movers'
// seats.
async function fireAt({ who, yaw }, { sc, shooter, aimed, other, observer, strafers, level3 }) {
  for (const c of [sc, shooter.c]) await cap.exec(c, "fua_unlagged_report reset", { quietMs: 120 });
  if (level3) await cap.exec(shooter.c, "fua_csnap_drawn reset", { quietMs: 120 });
  await strafeAndFire(shooter.c, strafers, 4);
  await cap.waitTics(sc, 35);
  const server = await report(sc), client = await report(shooter.c);
  const drawn = level3
    ? drawnLine(await cap.exec(shooter.c, "fua_csnap_drawn", { maxMs: 6000 })) : "";
  const healthOf = async (c) => ((await c.rpc("world.actors", { players: 1 }))?.actors || [])
    .find((a) => a.player === aimed.player)?.health;
  return { who, yaw, offsets: shotOffsets(server, client, aimed.player),
    others: shotOffsets(server, client, other.player), serverShots: server.shots.length,
    clientShots: client.shots.length, observerHealth: await healthOf(observer.c),
    serverHealth: await healthOf(sc), drawn, secondMoves: server.secondMoves ?? 0 };
}

export async function judgeNetplay(set, label, { config = {} } = {}) {
  const sc = set.server.c;
  const [shooter, target, second, observer] = set.clients;
  const threadedWas = await threadedOf(shooter.c);
  // [Kaori-Chani] After the join, as a client takes a dev-mode setting only from a cheats server.
  if (config.threaded) {
    await cap.exec(shooter.c, "fua_client_gamethread 1", { quietMs: 100 });
    await cap.waitTics(sc, 35);
  }
  const level3 = config.serverCvars?.fua_snap_nolegacy === 3;
  const strafers = [{ c: target.c, rests: false }];
  if (config.strafes) strafers.push({ c: second.c, rests: true });
  else await cap.exec(sc, `puke ${STEP_SCRIPT}`, { quietMs: 120 });
  for (const s of strafers) await cap.exec(s.c, "cl_run 1", { quietMs: 40 });
  const aims = [];
  for (const aim of AIMS) {
    const [aimed, other] = (aim.who === TARGET) ? [target, second] : [second, target];
    if (aims.length) {
      await cap.exec(shooter.c, "turn180", { quietMs: 40 });
      await cap.waitTics(sc, 35);
    }
    aims.push(await fireAt(aim, { sc, shooter, aimed, other, observer, strafers, level3 }));
  }
  const threadedNow = await threadedOf(shooter.c);
  const ran = (threadedNow === null) ? null : threadedNow - (threadedWas ?? 0);
  const extra = machineFaults(config, ran, aims.reduce((n, a) => n + a.secondMoves, 0));
  if (second.player !== SECOND_PLAYER) {
    extra.push(`the second player is number ${second.player}, whom the script doesn't step`);
  }
  if (config.threaded) await cap.exec(shooter.c, "fua_client_gamethread 0", { quietMs: 100 });
  return judgeUnlagged(label, { aims, level3, extra, judged: !config.reported });
}

// [rc4l] Cooperative with friendly fire, so each player keeps its own start and a shot still hurts (deathmatch starts are dealt at random and three players on two telefragged one), on loopback and at 100 ms of ping; --side NAME --cvar fua_debug_unlagged_ticoffset=3 shows a screen three tics behind failing it.
// [Kaori-Chani] A quarter of the damage, as every shot is now aimed at someone and none may die.
const FRIENDLY_FIRE = { teamdamage: 0.25 };
// [Kaori-Chani] The most each player's packet is held, in ms, so two commands land in one tic. The
// second player strafes there, as a step's tic is lost with a snapshot that comes out of order.
export const JITTER_MS = 60;
const seats = { players: 3, observers: 1 };
const legacy = { ...LEGACY_SERVER_CVARS, ...FRIENDLY_FIRE };
const level3 = { ...SNAP_SERVER_CVARS, fua_snap_nolegacy: 3, ...FRIENDLY_FIRE };
const LINKS = [["lan", {}], ["ping100", { lag: "100" }],
  ["jitter", { jitter: `${JITTER_MS},${JITTER_MS},${JITTER_MS},0`, secondMoves: true,
    strafes: true }]];
export const CONFIGS = [
  ...LINKS.map(([name, link]) => ({ name: `legacy${name}`, ...seats, ...link,
    serverCvars: legacy, reported: name === "jitter" })),
  ...[false, true].flatMap((threaded) => LINKS.map(([name, link]) => ({
    name: `snap3${name}${threaded ? "threaded" : ""}`, ...seats, ...link, threaded,
    serverCvars: level3 }))),
];

runScenarioIfMain(import.meta.url, () => ({ name: "unlaggedhit", wad: buildUnlaggedHitWad(), maps: ["MAP01"], configs: CONFIGS, judgeNetplay }), compareNetplay);
