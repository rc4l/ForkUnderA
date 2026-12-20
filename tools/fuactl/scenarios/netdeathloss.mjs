// [Kaori-Chani] A gunner's balls whose Death starts with zero-tic states that each spawn a
// client-side marker, then a two-tic visible state that spawns another and ends the ball, each
// death's first copy lost with its frame and its leave cutting the later copies: exit 0 when each
// client's markers match the server's deaths (B.23).
//
// usage:  node scenarios/netdeathloss.mjs
import { UdmfMap, wad, mapLumps, pk3 } from "../src/udmf.mjs";
import { acsScripts, callSpecial, PCD, SCRIPT } from "../src/acs.mjs";
import { SPECIAL } from "../src/doomnums.mjs";
import { runScenarioIfMain, compareNetplay } from "../src/template.mjs";
import * as cap from "../src/capture.mjs";
import { addPlayerStarts, actorRows, who, result } from "../src/netacs.mjs";
import { readEngineLog, SNAP_SERVER_CVARS, LEGACY_SERVER_CVARS } from "../src/netplay.mjs";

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

const fire = `    TROO F 1 A_SpawnProjectile("${BALL}", 32, 0, 0, CMF_AIMDIRECTION)\n`
  + `    TROO A ${GAP_TICS - 1}\n`;
// [Kaori-Chani] A client-side spawn of a client-side class, which the server skips, so a marker
// can't reach a client as a cosmetic event and only its mirror's Death makes one.
const marker = (cls) => `A_SpawnItemEx("${cls}", 0, 0, 0, 0, 0, 0, 0, `
  + "SXF_NOCHECKPOSITION | SXF_CLIENTSIDE)";
const lasting = (name) => `Actor ${name}\n{\n  +CLIENTSIDEONLY\n  +NOINTERACTION\n  States\n  {\n`
  + "  Spawn:\n    TNT1 A 3000\n    Stop\n  }\n}\n";

// [Kaori-Chani] The ball flies one looping state and does no damage.
export const DECORATE = `
Actor ${GUNNER} ${GUNNER_ED}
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
${fire.repeat(VOLLEY)}    TROO A -1
    Stop
  }
}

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
${lasting(TAIL)}`;

// [Kaori-Chani] Puked on the server: the gunner wakes, sees a player and fires its volley.
export const SCRIPTS = [
  { number: 1, type: SCRIPT.CLOSED,
    code: [...callSpecial(SPECIAL.Thing_Activate, [GUNNER_TID]), PCD.TERMINATE] },
];

export function buildLossMap() {
  const m = new UdmfMap();
  m.room(0, 0, ROOM[0], ROOM[1], { heightfloor: 0, heightceiling: 256, texturefloor: "FLOOR4_8",
    textureceiling: "CEIL3_5", lightlevel: 192 }, () => ({ side: { texturemiddle: "STARTAN2" } }));
  m.thing({ x: 448, y: 512, angle: 90, type: 1 });
  addPlayerStarts(m, [[640, 512], [832, 512], [1280, 512]]);
  m.thing({ x: GUNNER_X, y: LANE_Y, angle: 0, type: GUNNER_ED, id: GUNNER_TID, dormant: true });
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
// their leave, never sent or with later copies cut, and the leaves their copies held, each null
// without its line.
export function lossReportOf(text) {
  const s = String(text ?? "");
  const drop = s.match(/deathloss \d+ \((\d+) dropped\)/);
  const cut = s.match(/deaths dropped: (\d+) NEVER SENT, (\d+) with later copies cut/);
  const held = s.match(/leaves held for copies (\d+)/);
  return { dropped: drop ? Number(drop[1]) : null, neverSent: cut ? Number(cut[1]) : null,
    cut: cut ? Number(cut[2]) : null, held: held ? Number(held[1]) : null };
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
async function serverReport(set) {
  const inst = set.server.inst, from = readEngineLog(inst).length;
  await cap.exec(set.server.c, "fua_snap_stats 1", { quietMs: 100 });
  const done = () => /\[snap\] refresh:/.test(readEngineLog(inst).slice(from));
  for (let t = 0; (t < REPORT_TICS) && !done(); t += 5) await cap.waitTics(set.server.c, 5);
  return readEngineLog(inst).slice(from);
}

export async function judgeNetplay(set, label, { config } = {}) {
  const sc = set.server.c;
  const snap = Number(config?.serverCvars?.fua_snap ?? 0) !== 0;
  await cap.exec(sc, "fua_snap_debug_deathloss 1", { quietMs: 100 });
  if (snap) {
    await cap.exec(sc, `fua_snap_debug_ackdelay ${ACK_DELAY}`, { quietMs: 100 });
    await serverReport(set);
    await cap.exec(sc, "fua_snap_stats 60", { quietMs: 100 });
  }
  await cap.exec(sc, "puke 1", { quietMs: 100 });
  await cap.waitTics(sc, READ_TICS);
  const report = snap ? lossReportOf(await serverReport(set)) : null;
  if (snap) await cap.exec(sc, "fua_snap_stats 0", { quietMs: 100 });
  const faults = serverFaults(lossCounts(await actorRows(sc, { all: true })))
    .map((f) => `${who(set.server)}: ${f}`);
  if (report) faults.push(...reportFaults(report).map((f) => `${who(set.server)}: ${f}`));
  const named = [];
  for (const m of set.clients) {
    const counts = lossCounts(await actorRows(m.c, { all: true }));
    faults.push(...clientFaults(counts).map((f) => `${who(m)}: ${f}`));
    named.push(`${who(m)} ${counts.head}/${counts.tail}`);
  }
  const reportText = report ? `; the server dropped ${report.dropped} datagrams, and at their `
    + `leave cut ${report.cut} deaths' later copies and held ${report.held ?? 0} for them` : "";
  const r = result(label, faults, `each client's markers match the volley's ${VOLLEY} deaths, `
    + `${HEADS} ${HEAD} and one ${TAIL} a death`);
  return { ...r, line: `${r.line}; head/tail markers: ${named.join(", ")}${reportText}` };
}

// [Kaori-Chani] Legacy as the control, where each client's own copy runs the whole chain, then
// level 3; the judge sets the cvars on the server, as it does the report window.
export const CONFIGS = [
  { name: "legacy", players: 1, observers: 1, serverCvars: LEGACY_SERVER_CVARS },
  { name: "snap3", players: 1, observers: 1,
    serverCvars: { ...SNAP_SERVER_CVARS, fua_snap_nolegacy: 3 } },
];

runScenarioIfMain(import.meta.url, () => ({ name: "netdeathloss", wad: buildLossPk3(),
  maps: ["MAP01"], configs: CONFIGS, judgeNetplay }), compareNetplay);
