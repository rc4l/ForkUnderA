// [Kaori-Chani] A gunner's balls whose Death starts with zero-tic states that each spawn a
// client-side marker, then a two-tic visible state that spawns another and ends the ball, each
// death's first copy lost with its frame and its leave cutting the later copies: exit 0 when each
// client's markers match the server's deaths (B.23).
// [Kaori-Chani] A second gunner's rockets hit a target that moves away right after, in a Death that
// has left again by when the lost record is in: no client's smoke goes on past the hit, nor do its
// mirrors, waiting there for the record, make any. Each hit pushes the target too little to change
// the place it is told at, so the frame after tells its speed alone.
//
// usage:  node scenarios/netdeathloss.mjs
import { UdmfMap, wad, mapLumps, pk3 } from "../src/udmf.mjs";
import { acsScripts, callSpecial, PCD, SCRIPT } from "../src/acs.mjs";
import { SPECIAL } from "../src/doomnums.mjs";
import { runScenarioIfMain, compareNetplay } from "../src/template.mjs";
import * as cap from "../src/capture.mjs";
import { addPlayerStarts, actorRows, who, result } from "../src/netacs.mjs";
import { readEngineLog, SNAP_SERVER_CVARS } from "../src/netplay.mjs";

export const GUNNER = "ZxCutGunner", GUNNER_ED = 20533, GUNNER_TID = 25;
export const BALL = "ZxCutBall", HEAD = "ZxCutHead", TAIL = "ZxCutTail";
// [Kaori-Chani] The zero-tic states heading the ball's Death, each spawning one head marker.
export const HEADS = 2;
// [Kaori-Chani] The gunner fires east along its lane into the east wall, the starts off the lane.
export const GUNNER_X = 128, LANE_Y = 256, ROOM = [1536, 1024], LANE_BAND = 64;
// [Kaori-Chani] The balls the gunner fires, and the tics between them.
export const VOLLEY = 4, GAP_TICS = 35;
// [Kaori-Chani] A death's copies go 3 frames apart (SNAPCL_EVENT_TERMINAL_SPACING), so a visible
// state shorter than that ends the ball, and its leave cuts both later copies.
export const TERMINAL_SPACING = 3, DEATH_TICS = 2;
// [Kaori-Chani] The frames the server holds each client's acks at level 3, a real link's round
// trip, so the lost frame stays in doubt as long as it would there, not as briefly as on loopback.
export const ACK_DELAY = 4;
// [Kaori-Chani] The server's tics from the wake to the read: the volley, a flight of about 70
// tics, and a margin.
export const READ_TICS = (VOLLEY - 1) * GAP_TICS + 70 + 35;
// [Kaori-Chani] The tics a report may take to print, ten seconds.
export const REPORT_TICS = 350;

// [Kaori-Chani] The second lane: its gunner, rocket and target, the rocket's speed, the target's
// place and size, the tics after a hit it stands there and then stands aside, and the smoke.
export const ROCKETEER = "ZxRunGunner", ROCKETEER_ED = 20534;
export const ROCKET = "ZxRunRocket", TARGET = "ZxRunTarget", TARGET_ED = 20535;
export const PUFF = "ZxRunPuff", SPENT = "ZxRunSpent", ROCKET_SPEED = 20, ROCKET_RADIUS = 6;
export const RUN_Y = 800, TARGET_X = 768, TARGET_RADIUS = 20, STAY_TICS = 2, ASIDE_TICS = 20;
export const MOVE_SCRIPT = 2, ASIDE = 128;
// [Kaori-Chani] The rocket's Death, past the hit's own frame and over before its lost record is
// sent again, and the tics between two puffs of smoke.
export const RUN_DEATH = 8, PUFF_TICS = 4;
// [Kaori-Chani] Its damage and the target's mass, whose push is 0.39 units a tic: told as half a
// unit in the hit's lost frame and, slowed, as a quarter in the next, so it is sent again, and the
// first tic's move rounds to the same whole unit. A push told alike in both waits for the loss.
export const RUN_DAMAGE = 2, TARGET_MASS = 64;
// [Kaori-Chani] The tics the target stands before the first shot: run over so long, its speed puts
// it past all a rocket flies until its Death's next copy; nearer, a rocket could still stop at it.
export const STOOD_TICS = 350;
// [Kaori-Chani] Where a rocket stands as it hits: short of the target's box by under a step.
export const HIT_X = TARGET_X - TARGET_RADIUS - ROCKET_RADIUS;
// [Kaori-Chani] Units past there a puff may stand, as a mirror stops at the contact, which can be
// past the server's last step, and the wire rounds both.
export const PAST_SLACK = 9;
// [Kaori-Chani] How near to there a puff is of a mirror waiting: one of a tic it flew stands that
// tic's advance behind its start, so two of the least that smokes (ComputeTicsFlown).
export const WAIT_NEAR = (2 * ROCKET_SPEED) / 8;

const firing = (cls) => `    TROO F 1 A_SpawnProjectile("${cls}", 32, 0, 0, CMF_AIMDIRECTION)\n`
  + `    TROO A ${GAP_TICS - 1}\n`;
// [Kaori-Chani] A client-side spawn of a client-side class, which the server skips, so a marker
// can't reach a client as a cosmetic event and only its mirror's Death makes one.
const marker = (cls) => `A_SpawnItemEx("${cls}", 0, 0, 0, 0, 0, 0, 0, `
  + "SXF_NOCHECKPOSITION | SXF_CLIENTSIDE)";
const lasting = (name, over = "") => `Actor ${name}${over}\n{\n`
  + `  +CLIENTSIDEONLY\n  +NOINTERACTION\n  States\n  {\n`
  + "  Spawn:\n    TNT1 A 3000\n    Stop\n  }\n}\n";

const gunner = (cls, ed, shot) => `
Actor ${cls} ${ed}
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
${firing(shot).repeat(VOLLEY)}    TROO A -1
    Stop
  }
}
`;
// [Kaori-Chani] The ball flies one looping state and does no damage.
export const DECORATE = `${gunner(GUNNER, GUNNER_ED, BALL)}
Actor ${BALL}
{
  Projectile
  Radius 6
  Height 8
  Speed 20
  Damage 0
  States
  {
  Spawn:
    MISL A 1
    Loop
  Death:
${`    TNT1 A 0 ${marker(HEAD)}\n`.repeat(HEADS)}    MISL B ${DEATH_TICS} ${marker(TAIL)}
    Stop
  }
}

${lasting(HEAD)}
${lasting(TAIL)}
${gunner(ROCKETEER, ROCKETEER_ED, ROCKET)}
Actor ${ROCKET}
{
  Projectile
  Radius ${ROCKET_RADIUS}
  Height 8
  Speed ${ROCKET_SPEED}
  Damage (${RUN_DAMAGE})
  +ROCKETTRAIL
  States
  {
  Spawn:
    MISL A 1
    Loop
  Death:
    MISL B ${RUN_DEATH} ${marker(SPENT)}
    Stop
  }
}

Actor ${TARGET} ${TARGET_ED}
{
  Radius ${TARGET_RADIUS}
  Height 56
  Health 100000
  Mass ${TARGET_MASS}
  PainChance 256
  +SOLID
  +SHOOTABLE
  +NOBLOOD
  States
  {
  Spawn:
    BAR1 A -1
    Stop
  Pain:
    BAR1 A 1 ACS_ExecuteAlways(${MOVE_SCRIPT}, 0)
    Goto Spawn
  }
}

${lasting(PUFF, " replaces RocketSmokeTrail")}
${lasting(SPENT)}`;

const put = (y) => [0, TARGET_X * 65536, y * 65536, 0, 0]
  .flatMap((v) => [PCD.PUSHNUMBER, v]).concat(PCD.SETACTORPOSITION, PCD.DROP);

// [Kaori-Chani] Puked on the server: each gunner wakes, sees a player and fires its volley; and the
// one the hit target runs, which stands it aside and back again before the next.
export const SCRIPTS = [
  { number: 1, type: SCRIPT.CLOSED,
    code: [...callSpecial(SPECIAL.Thing_Activate, [GUNNER_TID]), PCD.TERMINATE] },
  { number: MOVE_SCRIPT, type: SCRIPT.CLOSED, code: [PCD.DELAYDIRECT, STAY_TICS,
    ...put(RUN_Y + ASIDE), PCD.DELAYDIRECT, ASIDE_TICS, ...put(RUN_Y), PCD.TERMINATE] },
];

export function buildLossMap() {
  const m = new UdmfMap();
  m.room(0, 0, ROOM[0], ROOM[1], { heightfloor: 0, heightceiling: 256, texturefloor: "FLOOR4_8",
    textureceiling: "CEIL3_5", lightlevel: 192 }, () => ({ side: { texturemiddle: "STARTAN2" } }));
  m.thing({ x: 448, y: 512, angle: 90, type: 1 });
  addPlayerStarts(m, [[640, 512], [832, 512], [1280, 512]]);
  m.thing({ x: GUNNER_X, y: LANE_Y, angle: 0, type: GUNNER_ED, id: GUNNER_TID, dormant: true });
  m.thing({ x: GUNNER_X, y: RUN_Y, angle: 0, type: ROCKETEER_ED, id: GUNNER_TID, dormant: true });
  m.thing({ x: TARGET_X, y: RUN_Y, angle: 180, type: TARGET_ED });
  return m;
}

export function buildLossPk3() {
  const behavior = acsScripts(SCRIPTS, []);
  return pk3([
    { name: "maps/MAP01.wad", data: wad(mapLumps("MAP01", buildLossMap(), { behavior })) },
    { name: "decorate.txt", data: DECORATE },
  ]);
}

// [Kaori-Chani] Whether a row stands in the lane, by its y.
export const inLane = (r) => Math.abs(r.y - LANE_Y) < LANE_BAND;

// [Kaori-Chani] One machine's balls still standing, and its markers in the lane and off it.
export function lossCounts(rows) {
  const counts = { balls: 0, head: 0, tail: 0, off: 0 };
  for (const r of rows || []) {
    if (r.c === BALL) counts.balls += 1;
    else if ((r.c === HEAD) || (r.c === TAIL)) {
      if (!inLane(r)) counts.off += 1;
      else counts[r.c === HEAD ? "head" : "tail"] += 1;
    }
  }
  return counts;
}

// [Kaori-Chani] A client's second lane: its rockets still there, its Deaths by the target, how far
// past the hit its smoke goes, its puffs before there, and those a waiting mirror made.
export function runCounts(rows) {
  const of = (cls) => (rows || []).filter((r) => (r.c === cls)
    && (Math.abs(r.y - RUN_Y) < LANE_BAND)).map((r) => r.x);
  const puffs = of(PUFF);
  return { rockets: of(ROCKET).length, spent: of(SPENT).length,
    puffs: puffs.filter((x) => x <= HIT_X - WAIT_NEAR).length,
    waiting: puffs.filter((x) => (x > HIT_X - WAIT_NEAR) && (x <= HIT_X + PAST_SLACK)).length,
    past: puffs.filter((x) => x > HIT_X + PAST_SLACK).length,
    most: Math.max(0, ...puffs.map((x) => x - HIT_X)) };
}

// [Kaori-Chani] Its faults: a Death short, no smoke on the way to be read, or smoke past the hit or
// made waiting there.
export function runFaults({ rockets, spent, puffs, waiting, past, most }) {
  const faults = [], flight = (HIT_X - GUNNER_X) / ROCKET_SPEED;
  if (rockets) faults.push(`${rockets} rockets still stand at the read`);
  if (spent !== VOLLEY) faults.push(`it shows ${spent} of the ${VOLLEY} rockets' Deaths`);
  if (puffs < (VOLLEY * flight) / (2 * PUFF_TICS)) {
    faults.push(`it shows only ${puffs} puffs of smoke on the rockets' way`);
  }
  if (waiting) faults.push(`its rockets made ${waiting} puffs of smoke waiting at the hit`);
  if (past) {
    faults.push(`${past} puffs of smoke stand past where the rockets hit, ${most.toFixed(0)} `
      + "units at most");
  }
  return faults;
}

// [Kaori-Chani] The server's faults: a ball still flying or dying at the read, or a marker, which
// only a client makes.
export function serverFaults({ balls, head, tail, off }) {
  const faults = [];
  if (balls) faults.push(`${balls} ${BALL} still stand at the read, not all ${VOLLEY} gone`);
  if (head + tail + off) faults.push(`it made ${head + tail + off} markers, which only a client `
    + "makes");
  return faults;
}

// [Kaori-Chani] A client's faults: head or tail markers other than the volley's deaths spawn, and
// any marker off the lane.
export function clientFaults({ head, tail, off }) {
  const faults = [];
  if (head !== HEADS * VOLLEY)
    faults.push(`it shows ${head} ${HEAD}, not the ${HEADS * VOLLEY} the zero-tic states of the `
      + `volley's ${VOLLEY} deaths spawn`);
  if (tail !== VOLLEY)
    faults.push(`it shows ${tail} ${TAIL}, not the ${VOLLEY} the visible states of the volley's `
      + `${VOLLEY} deaths spawn`);
  if (off) faults.push(`${off} markers stand off the lane`);
  return faults;
}

// [Kaori-Chani] A server report's datagrams fua_snap_debug_deathloss dropped, its deaths cut at
// their leave, never sent or with later copies cut, the leaves their copies held, and the last
// records kept and of those dropped with a client untold, each null without its line.
export function lossReportOf(text) {
  const s = String(text ?? "");
  const drop = s.match(/deathloss \d+ \((\d+) dropped\)/);
  const cut = s.match(/deaths dropped: (\d+) NEVER SENT, (\d+) with later copies cut/);
  const held = s.match(/leaves held for copies (\d+)/);
  const ends = s.match(/ended actors: (\d+) last records kept, (\d+) dropped untold/);
  return { dropped: drop ? Number(drop[1]) : null, neverSent: cut ? Number(cut[1]) : null,
    cut: cut ? Number(cut[2]) : null, held: held ? Number(held[1]) : null,
    ends: ends ? Number(ends[1]) : null, untold: ends ? Number(ends[2]) : null };
}

// [Kaori-Chani] The report's faults at level 3: too few frames dropped, or deaths reaching their
// leave with copies to go, cut or held, for the volley, which would leave B.23's case untested.
export function reportFaults({ dropped, neverSent, cut, held }) {
  const faults = [];
  if (!(dropped >= VOLLEY))
    faults.push(`the cvar dropped ${dropped ?? "no refresh line's"} datagrams, fewer than the `
      + `volley's ${VOLLEY} deaths, so no first copy was surely lost`);
  const reached = (cut ?? 0) + (held ?? 0);
  if (!(reached >= VOLLEY))
    faults.push(`${cut === null ? "no event deaths line's" : reached} deaths reached their leave `
      + `with copies to go, cut or held, fewer than the volley's ${VOLLEY}, so the leave's cut `
      + "went untested");
  if (neverSent) faults.push(`${neverSent} deaths were never sent, so their first copy wasn't `
    + "the one lost");
  return faults;
}

// [Kaori-Chani] `fua_snap_stats 1` on the server, then until it has written a refresh line past
// it, giving its log from the command.
export async function serverReport(set) {
  const inst = set.server.inst, from = readEngineLog(inst).length;
  await cap.exec(set.server.c, "fua_snap_stats 1", { quietMs: 100 });
  const done = () => /\[snap\] refresh:/.test(readEngineLog(inst).slice(from));
  for (let t = 0; (t < REPORT_TICS) && !done(); t += 5) await cap.waitTics(set.server.c, 5);
  return readEngineLog(inst).slice(from);
}

// [Kaori-Chani] What a report says of the last records, the server printing no line for none kept.
export const endsText = ({ ends, untold }) => (ends === null) ? "no last records reported"
  : `${ends} last records kept, ${untold} of them dropped with a client untold`;

// [Kaori-Chani] The most tics a server keeps a last record (SNAP_END_HOLD), and a few.
const END_TICS = 110;
// [Kaori-Chani] A loss lane's report, the server done with its last records: how many it gave up on
// tells a Death that never came to a client from one that a client left unrun.
export async function endsReport(set) {
  await cap.waitTics(set.server.c, END_TICS);
  const report = lossReportOf(await serverReport(set));
  return { ...report, text: endsText(report) };
}

export async function judgeNetplay(set, label) {
  const sc = set.server.c;
  await cap.exec(sc, "fua_snap_debug_deathloss 1", { quietMs: 100 });
  await cap.exec(sc, `fua_snap_debug_ackdelay ${ACK_DELAY}`, { quietMs: 100 });
  await serverReport(set);
  await cap.exec(sc, "fua_snap_stats 60", { quietMs: 100 });
  await cap.waitTics(sc, STOOD_TICS);
  await cap.exec(sc, "puke 1", { quietMs: 100 });
  await cap.waitTics(sc, READ_TICS);
  const report = lossReportOf(await serverReport(set));
  await cap.exec(sc, "fua_snap_stats 0", { quietMs: 100 });
  const faults = serverFaults(lossCounts(await actorRows(sc, { all: true })))
    .map((f) => `${who(set.server)}: ${f}`);
  faults.push(...reportFaults(report).map((f) => `${who(set.server)}: ${f}`));
  const named = [];
  for (const m of set.clients) {
    const rows = await actorRows(m.c, { all: true });
    const counts = lossCounts(rows), run = runCounts(rows);
    faults.push(...clientFaults(counts).map((f) => `${who(m)}: ${f}`));
    faults.push(...runFaults(run).map((f) => `${who(m)}: ${f}`));
    named.push(`${who(m)} ${counts.head}/${counts.tail}, ${run.puffs} puffs, `
      + `${run.waiting} waiting, ${run.past} past`);
  }
  const reportText = `; the server dropped ${report.dropped} datagrams, and at their `
    + `leave cut ${report.cut} deaths' later copies and held ${report.held ?? 0} for them; `
    + endsText(report);
  const r = result(label, faults, `each client's markers match the volley's ${VOLLEY} deaths, `
    + `${HEADS} ${HEAD} and one ${TAIL} a death, and no rocket smokes past its hit`);
  return { ...r, line: `${r.line}; head/tail markers: ${named.join(", ")}${reportText}` };
}

// [Doruk-Aksoy] Level 3, the judge setting the cvars on the server, as it does the report window.
export const CONFIGS = [
  { name: "snap3", players: 1, observers: 1,
    serverCvars: { ...SNAP_SERVER_CVARS, fua_snap_nolegacy: 3 } },
];

runScenarioIfMain(import.meta.url, () => ({ name: "netdeathloss", wad: buildLossPk3(),
  maps: ["MAP01"], configs: CONFIGS, judgeNetplay }), compareNetplay);
