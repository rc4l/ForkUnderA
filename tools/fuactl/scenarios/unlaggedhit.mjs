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
// [Kaori-Chani] What the shooter held is, at level 3, the last frame before the shot's command: the
// server's trace is held to where that frame showed the shooter and, from there, both others, and
// the client's own trace to the server's start. A shooter who strafes with and against the target,
// drawn at 60 and 144 frames a second, has all three; and with unlagged off on either side, or for
// a shooter a script jumps about, every shot leaves from their body.
// [Kaori-Chani] A living shooter who watches one mover's view as they shoot the other, on a
// jittered link, whose watched player is drawn on a tic of their own, has both held to the bar too.
// [Kaori-Chani] And a target a script runs at FAST units a tic, whose steps pass the slide's old
// 32, is held to it: the client must slide them and the server rewind them by one rule. So is one
// run into a wall and back, and one who stops and turns square every few tics.
// [Kaori-Chani] And that one on a jittered link, whose client draws them ahead while the next
// snapshot is late: some command must have told of such a tic, or the shots tested nothing.
// [Kaori-Chani] And both movers hung by reversed gravity from the ceiling, half a unit off a whole
// one, as they run: a server that has them by their feet's end otherwise is a body's height out.
//
// usage:  node scenarios/unlaggedhit.mjs
import { UdmfMap, wad, mapLumps } from "../src/udmf.mjs";
import { ACSF, acsScripts, callFunc, PCD, SCRIPT } from "../src/acs.mjs";
import { SPECIAL } from "../src/doomnums.mjs";
import { runScenarioIfMain, compareNetplay } from "../src/template.mjs";
import { parseConsoleJson } from "../src/telemetry.mjs";
import * as cap from "../src/capture.mjs";
import { LEGACY_SERVER_CVARS, playsPlayers, LEVEL2_SNAP_CVARS, SNAP_SERVER_CVARS } from "../src/netplay.mjs";

// [rc4l] Map units a shot's target may sit apart between the server's rewind and the shooter's client; set from the measured baseline.
export const OFFSET_BAR = 2;
// [rc4l] Shots each side may count apart and still be matched one by one.
export const COUNT_SLACK = 2;
// [Kaori-Chani] Units between a client's own trace's start and the server's, which take the same
// steps back along the same commands; and between a shot's start and the body it should leave from.
export const TRACE_BAR = 0.5, BODY_BAR = 0.01;
// [Kaori-Chani] The tics back a shooter's frame is told of, past which a shot isn't judged.
export const MOST_BACK = 2;

// [Kaori-Chani] The room, the shooter's start on its middle line facing east, and the movers' on it
// to each side, with room for a run away from the shooter.
export const ROOM = [1600, 512], SHOOTER_X = 800, TARGET_X = 1056, SECOND_X = 544, LINE_Y = 256;
// [Kaori-Chani] The second player's steps, STEP units every EVERY tics, STEPS one way and then the
// other: rests a client draws as four tics' motion, each move within the four that make a series
// (SNAP_TELEPORT_SERIES_TICS), and slower than the runner, whose tic one for both would be.
export const STEP = 6, EVERY = 4, STEPS = 8;
// [Kaori-Chani] The second player's number, their TID (FIRST_TID on from it), and the script puked.
export const SECOND_PLAYER = 2, FIRST_TID = 41, STEP_SCRIPT = 2;
// [Kaori-Chani] The script that jumps the shooter HOP units over and back every HOP_EVERY tics,
// which no weapon's refire divides, so some shots leave within two commands of a jump.
export const HOP_SCRIPT = 3, HOP = 96, HOP_EVERY = 5;
// [Kaori-Chani] The script that runs the target FAST units a tic up and down the line of fire, LEG
// tics each way about their start.
export const FAST_SCRIPT = 4, FAST = 40, LEG = 8, FAR_STEP = 32;
// [Kaori-Chani] The script that puts the target WALL_FROM units short of the far wall and runs them
// at it and back, [units a tic, tics] each, in 9 tics, which the pistol's 14 meet at every one.
export const WALL_SCRIPT = 5, WALL_FROM = 60, WALL_RUNS = [[26, 5], [-25, 4]];
// [Kaori-Chani] And the one that stops them and turns them square, [east, north, tics] each, about
// where they are in 15 tics, on top of their own strafe.
export const TURN_SCRIPT = 6, TURNS = [[16, 0, 3], [0, 0, 2], [0, 16, 3], [-16, 0, 3], [0, -16, 3],
  [0, 0, 1]];
// [Kaori-Chani] The script that hangs both movers from the ceiling, its height and theirs, and the
// tics they are given to fall up to it.
export const HANG_SCRIPT = 7, CEILING = 255.5, HEIGHT = 56, HANG_TICS = 70;
const STRINGS = ["DONTTHRUST", "REVERSEGRAVITY"];

// [Kaori-Chani] SetActorPosition(tid, x + by, y + over, z, 0), then the wait.
const stepBy = (tid, by, over = 0, every = EVERY) => [PCD.PUSHNUMBER, tid, PCD.PUSHNUMBER, tid,
  PCD.GETACTORX, PCD.PUSHNUMBER, by * 65536, PCD.ADD, PCD.PUSHNUMBER, tid, PCD.GETACTORY,
  PCD.PUSHNUMBER, over * 65536, PCD.ADD, PCD.PUSHNUMBER, tid, PCD.GETACTORZ, PCD.PUSHNUMBER, 0,
  PCD.SETACTORPOSITION, PCD.DROP, PCD.DELAYDIRECT, every];

// [Kaori-Chani] SetActorVelocity(target, speed, north, 0, false, false), then a tic, `tics` times.
const fastFor = (tics, speed, north = 0) => Array.from({ length: tics }, () => [
  ...callFunc(ACSF.SetActorVelocity, [FIRST_TID + 1, speed * 65536, north * 65536, 0, 0, 0]),
  PCD.DROP, PCD.DELAYDIRECT, 1]).flat();

// [Kaori-Chani] Each player's TID as they enter, and no push from a hit, which would have the
// second player glide between steps; and the steps, without end, by whoever holds `tid`.
export const scriptsFor = (tid = FIRST_TID + SECOND_PLAYER) => [
  { number: 1, type: SCRIPT.ENTER, code: [PCD.PUSHNUMBER, 0, PCD.PLAYERNUMBER, PCD.PUSHNUMBER,
    FIRST_TID, PCD.ADD, PCD.LSPEC1 + 1, SPECIAL.Thing_ChangeTID,
    ...callFunc(ACSF.SetActorFlag, [0, STRINGS.indexOf("DONTTHRUST"), 1]), PCD.DROP,
    PCD.TERMINATE] },
  { number: STEP_SCRIPT, type: SCRIPT.CLOSED, code: (start) => [
    ...[STEP, -STEP].flatMap((by) => Array.from({ length: STEPS }, () => stepBy(tid, by)).flat()),
    PCD.GOTO, 8 + 4 * start, PCD.TERMINATE] },
  { number: HOP_SCRIPT, type: SCRIPT.CLOSED, code: (start) => [
    ...[HOP, -HOP].flatMap((over) => stepBy(FIRST_TID, 0, over, HOP_EVERY)),
    PCD.GOTO, 8 + 4 * start, PCD.TERMINATE] },
  { number: FAST_SCRIPT, type: SCRIPT.CLOSED, code: (start) => {
    const half = fastFor(LEG / 2, FAST);
    return [...half, ...fastFor(LEG, -FAST), ...fastFor(LEG, FAST),
      PCD.GOTO, 8 + 4 * (start + half.length), PCD.TERMINATE];
  } },
  { number: WALL_SCRIPT, type: SCRIPT.CLOSED, code: (start) => {
    const put = [FIRST_TID + 1, (ROOM[0] - WALL_FROM) * 65536, LINE_Y * 65536, 0, 0]
      .flatMap((v) => [PCD.PUSHNUMBER, v]).concat(PCD.SETACTORPOSITION, PCD.DROP);
    return [...put, ...WALL_RUNS.flatMap(([speed, tics]) => fastFor(tics, speed)),
      PCD.GOTO, 8 + 4 * (start + put.length), PCD.TERMINATE];
  } },
  { number: TURN_SCRIPT, type: SCRIPT.CLOSED, code: (start) => [
    ...TURNS.flatMap(([east, north, tics]) => fastFor(tics, east, north)),
    PCD.GOTO, 8 + 4 * start, PCD.TERMINATE] },
  { number: HANG_SCRIPT, type: SCRIPT.CLOSED, code: [
    ...[1, SECOND_PLAYER].flatMap((p) => [...callFunc(ACSF.SetActorFlag,
      [FIRST_TID + p, STRINGS.indexOf("REVERSEGRAVITY"), 1]), PCD.DROP]), PCD.TERMINATE] }];

// [rc4l] A long room: the shooter's start facing east at the target's, and the observer's beside
// the shooter out of the line of fire.
// [Kaori-Chani] The movers face across the line, the target south and the second player north, so
// each's strafe left is a run away from the shooter.
export function buildUnlaggedHitWad(scripts = scriptsFor()) {
  const m = new UdmfMap();
  m.room(0, 0, ...ROOM, { heightfloor: 0, heightceiling: Math.floor(CEILING), ceilingplane_a: 0,
    ceilingplane_b: 0, ceilingplane_c: -1, ceilingplane_d: CEILING, texturefloor: "FLOOR4_8",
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

// [Kaori-Chani] A place of a report's by the letters before its axes, null where it has none.
const place = (o, name) => ((o?.[`${name}x`] === undefined) ? null
  : [o[`${name}x`], o[`${name}y`], o[`${name}z`]]);
const apart = (a, b) => ((a && b) ? Math.hypot(a[0] - b[0], a[1] - b[1], a[2] - b[2]) : NaN);
const less = (a, b) => ((a && b) ? a.map((v, i) => v - b[i]) : null);

// [rc4l] Each shot matched by number: the target's distance between the server's rewound place and the shooter's client's, and between its present place and the client's.
// [Kaori-Chani] With `shown`, against the last frame's places, each from the shooter's own, as that
// is what they aimed along: `own` is how far apart the two sides had the shooter, `trace` how far
// the client's trace started from the server's, and `age` the frame's tics before the command.
export function shotOffsets(serverReport, clientReport, target, shown = false) {
  const byN = new Map((clientReport?.shots || []).map((s) => [s.n, s]));
  const out = [];
  for (const s of serverReport?.shots || []) {
    const c = byN.get(s.n);
    const a = (s.players || []).find((p) => p.p === target), b = (c?.players || []).find((p) => p.p === target);
    const held = place(b, shown ? "s" : ""), own = place(c, "o"), left = place(s, "o");
    if (!a || !held || (shown && !own)) continue;
    const at = place(a, "");
    out.push({ n: s.n,
      rewound: shown ? apart(less(at, left), less(held, own)) : apart(at, held),
      present: apart(place(a, "p"), held),
      ...(shown ? { own: apart(left, own), trace: apart(left, place(c, "t")), age: c.back } : {}),
      back: s.tic - (a.drawn ?? s.drawn ?? s.rewind), hit: s.hit === target, angle: s.angle });
  }
  return out;
}

// [Kaori-Chani] The two aims, by who is aimed at, the way the shooter faces and how far off it a
// shot may leave: past a refire's 5.6 degrees, short of the other way.
export const TARGET = "the target", SECOND = "the second player";
export const AIMS = [{ who: TARGET, yaw: 0 }, { who: SECOND, yaw: 180 }];
export const AIM_SLACK = 12;
// [Kaori-Chani] The aims of a strafing shooter, both at the target, who runs the way they do and
// then the other; and the one aim of a shooter whose shots should leave from their body.
export const STRAFE_AIMS = [{ who: TARGET, yaw: 0, way: ", strafed with" },
  { who: TARGET, yaw: 0, way: ", strafed against" }];
export const BODY_AIMS = STRAFE_AIMS.slice(0, 1);
// [Kaori-Chani] The presses of spynext from watching player `from` to `to`, of `count` in the game.
export const spyPresses = (from, to, count) => (to - from + count) % count;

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
// [Kaori-Chani] And there the shooter's own place too, and the client's trace's start; a shot whose
// frame was drawn past MOST_BACK tics before is told and not judged.
export function judgeAim({ who, yaw, way = "", offsets: all, others: allOthers, serverShots,
  clientShots, observerHealth, serverHealth, drawn = "" }, level3 = true) {
  const faults = [];
  const fresh = (o) => !(o.age > MOST_BACK);
  const offsets = all.filter(fresh), others = allOthers.filter(fresh);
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
  const held = [[`${who}, aimed at${way},`, offsets], [`${other}, not aimed at,`, others]];
  for (const [name, shots] of level3 ? held : []) {
    const past = shots.filter((s) => !(s.rewound <= OFFSET_BAR)).length;
    if (past) {
      faults.push(`${name} sat past ${OFFSET_BAR} units from where the shooter held them on `
        + `${past} of ${shots.length} shots, ${figuresOf(shots).max.toFixed(1)} at most`);
    }
  }
  const starts = [["own", OFFSET_BAR, "server's shots", "where the last frame showed the shooter"],
    ["trace", TRACE_BAR, "client's traces", "where the server's did"]];
  for (const [key, bar, what, where] of level3 ? starts : []) {
    const past = offsets.map((o) => o[key]).filter((x) => !(x <= bar));
    if (past.length) {
      const known = past.filter(Number.isFinite);
      faults.push(`${past.length} of ${offsets.length} of the ${what} at ${who}${way} left past `
        + `${bar} units from ${where}, ${(known.length < past.length)
          ? `${past.length - known.length} from nowhere told`
          : `${Math.max(...known).toFixed(1)} at most`}`);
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
  const over = (key) => figuresOf(offsets.map((s) => ({ rewound: s[key] })));
  const own = !(offsets[0]?.own >= 0) ? "" : `, the shooter's own ${said(over("own"))}, frames `
    + `${Math.max(...offsets.map((s) => s.age)).toFixed(2)} tics before at most`
    + ((all.length > offsets.length) ? `, ${all.length - offsets.length} older left out` : "");
  const figures = `at ${who}${way} ${offsets.length} shots, `
    + `${offsets.filter((s) => s.hit).length} hits, `
    + `rewound offset ${said(f)}, unrewound p50 ${present.toFixed(2)}, rewind ${back} tics, the `
    + `other's ${said(o)}${own}${drawn ? `, ${drawn}` : ""}`;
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

// [Kaori-Chani] A config whose shots all leave from the shooter's body: the server's and the
// client's own trace of them, and, with unlagged off, the target where they stand. Void unless the
// thing it is held against was there: a frame that showed the shooter elsewhere, or a jump.
export function judgeBody(label, { server, client, target, hops = false, extra = [] }) {
  const faults = [...extra];
  const at = (shots, name) => shots.filter((s) => !(apart(place(s, name), place(s, "b"))
    <= BODY_BAR));
  const shots = server?.shots ?? [], own = client?.shots ?? [];
  if ((shots.length < 4) || (own.length < 4)) {
    faults.push(`only ${shots.length} shots on the server and ${own.length} on the shooter`);
  }
  for (const [list, name, whose] of [[shots, "o", "server's"], [own, "t", "client's"]]) {
    const past = at(list, name);
    if (past.length) {
      faults.push(`${past.length} of ${list.length} of the ${whose} shots left from elsewhere than `
        + "the shooter's body");
    }
  }
  const theirs = shots.map((s) => (s.players || []).find((p) => p.p === target)).filter(Boolean);
  const moved = theirs.filter((p) => !(apart(place(p, ""), place(p, "p")) <= BODY_BAR)).length;
  if (!hops && moved) faults.push(`the target was rewound on ${moved} of ${theirs.length} shots`);
  const places = new Set(shots.map((s) => Math.round(s.by / HOP))).size;
  const elsewhere = own.filter((s) => apart(place(s, "o"), place(s, "b")) > OFFSET_BAR).length;
  if (hops && (places < 2)) faults.push("no jump came between the shots, so they tested nothing");
  if (!hops && !elsewhere) {
    faults.push("no frame showed the shooter away from their body, so the shots tested nothing");
  }
  const figures = `${shots.length} shots, ${hops ? `from ${places} places`
    : `${elsewhere} of ${own.length} with the shooter shown elsewhere`}`;
  return faults.length ? { line: `FAIL ${label}: ${faults.join("; ")} (${figures})`, failed: 1 }
    : { line: `PASS ${label}: all left from the shooter's body, ${figures}`, failed: 0 };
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

// [Kaori-Chani] And of a strafing shooter and their target, half a second each way about where they
// began. The shooter faces east and the target south, so the target's back is the shooter's left.
export function sidesAt(quarter, way) {
  const first = Math.floor((quarter + 1) / 2) % 2 === 0;
  return { shooter: first ? "moveleft" : "moveright",
    target: (first === (way === STRAFE_AIMS[0].way)) ? "back" : "forward" };
}

// [rc4l] The target strafes one way then the other while the shooter fires, a second each way, for
// seconds.
// [Kaori-Chani] And so does each of `strafers`, { c, rests }, or as its own `at` has it.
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
      await Promise.all(movers.map((m) => turn(m, m.at ? m.at(q) : strafeAt(q, m.rests))));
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

// [Kaori-Chani] What a fast config's target didn't do: pass FAR_STEP units a tic, by how far each
// shot was rewound over how many tics.
// [Doruk-Aksoy] The fastest shot's, since a rewind that spans the target's turn reads slower than it ran.
export function fastFaults(offsets) {
  const speed = Math.max(...offsets.filter((o) => o.back >= 1).map((o) => o.present / o.back), 0);
  return (speed > FAR_STEP) ? [] : [`the target ran at ${speed.toFixed(1)} units a tic, not past `
    + `${FAR_STEP}, so their slide tested nothing`];
}

// [Kaori-Chani] What a wall config's target didn't do: stand against the far wall, their box's
// radius off it, as some shot left.
export function wallFaults(shots, target) {
  const xs = shots.flatMap((s) => (s.players || []).filter((p) => p.p === target).map((p) => p.px));
  const most = Math.max(...xs);
  return (most >= ROOM[0] - 16 - 1) ? [] : [`the target came to ${most.toFixed(1)} at most as the `
    + "shots left, not to the wall, so it tested nothing"];
}

// [Kaori-Chani] What a hung config's movers didn't do: hang from the ceiling as each shot left.
export function hungFaults(shots, movers) {
  const zs = shots.flatMap((s) => (s.players || []).filter((p) => movers.includes(p.p))
    .map((p) => p.pz));
  const off = zs.filter((z) => !(Math.abs(z + HEIGHT - CEILING) <= BODY_BAR)).length;
  return (zs.length && !off) ? [] : [`a mover was off the ceiling on ${off} of ${zs.length} reads, `
    + "so the shots tested nothing"];
}

// [Kaori-Chani] What an aim on a jittered link didn't have: a command that told of a tic drawn
// ahead of its record, by the shooter's fua_csnap_drawn line.
export function gapFaults({ who, drawn }) {
  const m = /(\d+) on a tic drawn ahead/.exec(drawn ?? "");
  return (Number(m?.[1]) > 0) ? [] : [`no command as the shooter fired at ${who} was on a tic `
    + "drawn ahead, so no shot tested one"];
}

// [Kaori-Chani] A level-3 client's own word that it watches `other`: of every player but itself it
// keeps a mirror, save the one it watches.
export function watchFaults(rows, other) {
  const theirs = (rows ?? []).filter((r) => r.player === other.player);
  if (theirs.length === 0) return [`the shooter's client holds no player ${other.player}`];
  return theirs.some((r) => r.mirror) ? [`the shooter wasn't watching player ${other.player}`] : [];
}

// [Kaori-Chani] The line fua_csnap_drawn prints, on how the shooter's fills drew the players.
export function drawnLine(text) {
  return /drawn players: .*/.exec(String(text ?? ""))?.[0].trim() ?? "";
}

export const threadedOf = async (c) =>
  threadedTics(await cap.exec(c, "fua_gamethread_report", { maxMs: 6000 }));

// [Doruk-Aksoy] Has a client run its tics on its game thread, the default, or inline.
export const setThreaded = (c, on) =>
  cap.exec(c, `fua_client_gamethread ${on ? 1 : 0}`, { quietMs: 100 });

// [Kaori-Chani] One aim's fire and what both sides make of it, `aimed` and `other` the movers'
// seats.
async function fireAt({ who, yaw, way },
  { sc, shooter, aimed, other, observer, strafers, level3 }) {
  for (const c of [sc, shooter.c]) await cap.exec(c, "fua_unlagged_report reset", { quietMs: 120 });
  if (level3) await cap.exec(shooter.c, "fua_csnap_drawn reset", { quietMs: 120 });
  await strafeAndFire(shooter.c, strafers, 4);
  await cap.waitTics(sc, 35);
  const server = await report(sc), client = await report(shooter.c);
  const drawn = level3
    ? drawnLine(await cap.exec(shooter.c, "fua_csnap_drawn", { maxMs: 6000 })) : "";
  const healthOf = async (c) => ((await c.rpc("world.actors", { players: 1 }))?.actors || [])
    .find((a) => a.player === aimed.player)?.health;
  return { who, yaw, way, server, client,
    offsets: shotOffsets(server, client, aimed.player, level3),
    others: shotOffsets(server, client, other.player, level3), serverShots: server.shots.length,
    clientShots: client.shots.length, observerHealth: await healthOf(observer.c),
    serverHealth: await healthOf(sc), drawn, secondMoves: server.secondMoves ?? 0 };
}

export async function judgeNetplay(set, label, { config = {} } = {}) {
  const sc = set.server.c;
  const [shooter, target, second, observer] = set.clients;
  await setThreaded(shooter.c, config.threaded);
  await cap.waitTics(sc, 35);
  const threadedWas = await threadedOf(shooter.c);
  const played = playsPlayers(config);
  // [Kaori-Chani] A strafing shooter has the second player rest; one a script jumps, all but it.
  const sides = (way) => [{ c: shooter.c, at: (q) => sidesAt(q, way).shooter },
    { c: target.c, at: (q) => sidesAt(q, way).target }];
  const strafers = (config.hops || config.fast || config.wall) ? []
    : [{ c: target.c, rests: false }];
  if (config.strafes) strafers.push({ c: second.c, rests: true });
  else if (config.hops) await cap.exec(sc, `puke ${HOP_SCRIPT}`, { quietMs: 120 });
  else if (!config.sides) await cap.exec(sc, `puke ${STEP_SCRIPT}`, { quietMs: 120 });
  for (const [on, script] of [[config.fast, FAST_SCRIPT], [config.wall, WALL_SCRIPT],
    [config.turns, TURN_SCRIPT]]) {
    if (on) await cap.exec(sc, `puke ${script}`, { quietMs: 120 });
  }
  if (config.hung) {
    await cap.exec(sc, `puke ${HANG_SCRIPT}`, { quietMs: 120 });
    await cap.waitTics(sc, HANG_TICS);
  }
  for (const m of [shooter, target, second]) await cap.exec(m.c, "cl_run 1", { quietMs: 40 });
  const aims = [];
  const unwatched = [];
  let watched = shooter.player;
  for (const aim of config.body ? BODY_AIMS : config.sides ? STRAFE_AIMS : AIMS) {
    const [aimed, other] = (aim.who === TARGET) ? [target, second] : [second, target];
    if (config.watches) {
      for (let n = spyPresses(watched, other.player, set.clients.length); n > 0; n--) {
        await cap.exec(shooter.c, "spynext", { quietMs: 60 });
      }
      watched = other.player;
      await cap.waitTics(sc, 35);
    }
    if (aims.length && !config.sides) {
      await cap.exec(shooter.c, "turn180", { quietMs: 40 });
      await cap.waitTics(sc, 35);
    }
    aims.push(await fireAt(aim, { sc, shooter, aimed, other, observer, level3: played,
      strafers: config.sides ? sides(aim.way) : strafers }));
    if (config.watches && played) {
      const rows = (await shooter.c.rpc("world.actors", { players: true, mirrors: true })).actors;
      unwatched.push(...watchFaults(rows, other));
    }
  }
  const threadedNow = await threadedOf(shooter.c);
  const ran = (threadedNow === null) ? null : threadedNow - (threadedWas ?? 0);
  const extra = machineFaults(config, ran, aims.reduce((n, a) => n + a.secondMoves, 0));
  extra.push(...unwatched);
  if (config.fast && played) extra.push(...fastFaults(aims[0].offsets));
  if (config.gaps && played) extra.push(...aims.flatMap(gapFaults));
  if (config.wall) extra.push(...wallFaults(aims.flatMap((a) => a.server.shots), target.player));
  if (config.hung) {
    extra.push(...hungFaults(aims.flatMap((a) => a.server.shots), [target.player, second.player]));
  }
  if (second.player !== SECOND_PLAYER) {
    extra.push(`the second player is number ${second.player}, whom the script doesn't step`);
  }
  await setThreaded(shooter.c, true);
  if (config.body) {
    return judgeBody(label, { ...aims[0], target: target.player, hops: !!config.hops, extra });
  }
  return judgeUnlagged(label, { aims, level3: played, extra, judged: !config.reported });
}

// [rc4l] Cooperative with friendly fire, so each player keeps its own start and a shot still hurts (deathmatch starts are dealt at random and three players on two telefragged one), on loopback and at 100 ms of ping; --side NAME --cvar fua_debug_unlagged_ticoffset=3 shows a screen three tics behind failing it.
// [Kaori-Chani] A quarter of the damage, as every shot is now aimed at someone and none may die.
const FRIENDLY_FIRE = { teamdamage: 0.25 };
// [Kaori-Chani] The most each player's packet is held, in ms, so two commands land in one tic. The
// second player strafes there, as a step's tic is lost with a snapshot that comes out of order.
export const JITTER_MS = 60;
const seats = { players: 3, observers: 1 };
const legacy = { ...LEGACY_SERVER_CVARS, ...FRIENDLY_FIRE };
const level2 = { ...LEVEL2_SNAP_CVARS, ...FRIENDLY_FIRE };
const level3 = { ...SNAP_SERVER_CVARS, fua_snap_nolegacy: 3, ...FRIENDLY_FIRE };
const LINKS = [["lan", {}], ["ping100", { lag: "100" }],
  ["jitter", { jitter: `${JITTER_MS},${JITTER_MS},${JITTER_MS},0`, secondMoves: true,
    strafes: true }]];
// [Kaori-Chani] A strafing shooter's frames a second, held back by the client alone.
export const RATES = [60, 144];
// [Kaori-Chani] And a body config's, off the pistol's 14 tics, which at 60 are 24 frames to the
// frame, so every shot of a run left at one point between tics, some runs' too near a tic's end.
export const BODY_RATE = 57;
// [Kaori-Chani] The jittered link again, for a shooter who watches whoever they don't shoot at.
const watching = { ...seats, ...LINKS.find(([name]) => name === "jitter")[1], watches: true };
const drawnAt = (fps) => ({ vid_maxfps: fps, vid_vsync: 0 });
const strafing = { ...seats, sides: true };
// [Kaori-Chani] On a LAN a target is drawn where it stands, so a rewind tells nothing of its speed.
const fast = { ...seats, fast: true, lag: "60", clientCvars: drawnAt(RATES[1]) };
const wall = { ...seats, wall: true, clientCvars: drawnAt(RATES[1]) };
const turns = { ...seats, turns: true, clientCvars: drawnAt(RATES[1]) };
const hung = { ...seats, hung: true, lag: "60", clientCvars: drawnAt(RATES[1]) };
const gaps = { ...turns, ...LINKS.find(([name]) => name === "jitter")[1], gaps: true };
export const CONFIGS = [
  ...LINKS.map(([name, link]) => ({ name: `legacy${name}`, ...seats, ...link,
    serverCvars: legacy, reported: name === "jitter" })),
  // [MGOOOOOO] Level 2 plays the others as well, held to the same bars.
  ...LINKS.map(([name, link]) => ({ name: `level2${name}`, ...seats, ...link, serverCvars: level2 })),
  { name: "level2fast", ...fast, serverCvars: level2 },
  ...[false, true].flatMap((threaded) => LINKS.map(([name, link]) => ({
    name: `snap3${name}${threaded ? "threaded" : ""}`, ...seats, ...link, threaded,
    serverCvars: level3 }))),
  { name: `legacystrafe${RATES[0]}`, ...strafing, serverCvars: legacy,
    clientCvars: drawnAt(RATES[0]), reported: true },
  ...[false, true].flatMap((threaded) => RATES.map((fps) => ({
    name: `snap3strafe${fps}${threaded ? "threaded" : ""}`, ...strafing, threaded,
    serverCvars: level3, clientCvars: drawnAt(fps) }))),
  { name: "snap3serveroff", ...strafing, body: true,
    serverCvars: { ...level3, sv_nounlagged: 1 }, clientCvars: drawnAt(BODY_RATE) },
  { name: "snap3clientoff", ...strafing, body: true, serverCvars: level3,
    clientCvars: { ...drawnAt(BODY_RATE), cl_unlagged: 0 } },
  { name: "snap3jumped", ...seats, body: true, hops: true, serverCvars: level3,
    clientCvars: drawnAt(RATES[0]) },
  { name: "legacywatching", ...watching, serverCvars: legacy, reported: true },
  ...[false, true].map((threaded) => ({ name: `snap3watching${threaded ? "threaded" : ""}`,
    ...watching, threaded, serverCvars: level3 })),
  { name: "legacyfast", ...fast, serverCvars: legacy, reported: true },
  ...[false, true].map((threaded) => ({ name: `snap3fast${threaded ? "threaded" : ""}`,
    ...fast, threaded, serverCvars: level3 })),
  ...[["wall", wall], ["turns", turns], ["turnsjitter", gaps],
    ["hung", hung]].flatMap(([name, c]) => [
    { name: `legacy${name}`, ...c, serverCvars: legacy, reported: true },
    { name: `snap3${name}`, ...c, serverCvars: level3 }]),
  { name: "snap3turnsjitterthreaded", ...gaps, threaded: true, serverCvars: level3 },
];

runScenarioIfMain(import.meta.url, () => ({ name: "unlaggedhit", wad: buildUnlaggedHitWad(), maps: ["MAP01"], configs: CONFIGS, judgeNetplay }), compareNetplay);
