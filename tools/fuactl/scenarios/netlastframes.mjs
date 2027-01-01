// [Kaori-Chani] Actors whose last timed frame leads to instant ones and Stop, so the server runs
// those and destroys the actor in one tic, which no record shows: exit 0 when each client makes
// their effects once, where and when the server's ran, and none for an actor a script removed.
// [Kaori-Chani] A monster, a barrel, a missile, a puff and a trail, with and without a jump in the
// last frames, and with the last timed frame cut, stretched or random. Beside each marker only a
// client makes, one only the server has says what ran; both rise a unit a tic, so their heights
// give when each was made, against one made in the timed frame before.
//
// usage:  [FUA_LASTLOG=1] node scenarios/netlastframes.mjs
import { UdmfMap, wad, mapLumps, pk3 } from "../src/udmf.mjs";
import { ACSF, acsScripts, callFunc, callSpecial, PCD, SCRIPT } from "../src/acs.mjs";
import { SPECIAL } from "../src/doomnums.mjs";
import { runScenarioIfMain, compareNetplay } from "../src/template.mjs";
import * as cap from "../src/capture.mjs";
import { addPlayerStarts, actorRows, who, result } from "../src/netacs.mjs";
import { addClient, SNAP_SERVER_CVARS } from "../src/netplay.mjs";
import { endsReport, serverReport } from "./netdeathloss.mjs";

// [Kaori-Chani] The tics of a timed frame, those into the last one a script removes an actor, and
// a last frame longer than a record tells (254).
export const STAY = 14, CUT_AT = 6, CUT_LATE = 13, SLOW = 270;
// [Kaori-Chani] The last frames: a letter is an instant frame that leaves its marker and says so,
// any other word a line of its own.
const PLAIN = ["A", "B", "Stop"];
const JUMP = ["A_Jump(128, \"Go\")", "A", "Stop", "Go:", "B", "Stop"];
const IF = ["A", "A_JumpIf(health <= 0, \"Go\")", "B", "Stop", "Go:", "C", "Stop"];
const remove = (after) => `BAL1 D ${STAY} ACS_ExecuteAlways(${after === CUT_AT ? 2 : 3}, 0)`;
export const KINDS = ["monster", "barrel", "shot", "puff", "trail"];
// [Kaori-Chani] Each case: its actor, its last timed frame, what follows, and the ways it can go.
export const CASES = [
  ...KINDS.map((kind) => ({ name: kind, kind, end: PLAIN, ways: ["AB"] })),
  ...KINDS.map((kind) => (kind === "barrel" ? { name: "barrel if", kind, end: IF, ways: ["AC"] }
    : { name: `${kind} jump`, kind, end: JUMP, ways: ["A", "B"] })),
  ...KINDS.map((kind) => ({ name: `${kind} removed`, kind, last: remove(CUT_AT), end: PLAIN,
    ways: [""] })),
  { name: "barrel removed late", kind: "barrel", last: remove(CUT_LATE), end: PLAIN, ways: [""] },
  { name: "monster short", kind: "monster", last: "BAL1 D 12 A_SetTics(3)", end: PLAIN,
    ways: ["AB"] },
  { name: "barrel long", kind: "barrel", last: "BAL1 D 3 A_SetTics(12)", end: PLAIN,
    ways: ["AB"] },
  { name: "trail random", kind: "trail", last: "BAL1 D random(3, 12)", end: PLAIN, ways: ["AB"] },
  { name: "barrel slow", kind: "barrel", last: `BAL1 D ${SLOW}`, end: PLAIN, ways: ["AB"] },
  ...["monster", "barrel", "shot"].map((kind) => ({ name: `${kind} far`, kind, end: PLAIN,
    ways: ["AB"], far: true })),
];
// [Kaori-Chani] T is made in the timed frame before the last.
export const LETTERS = ["A", "B", "C"], TIMED = "T";
export const ED_NUM = 20600, NAME = "ZxLast", MARK = "ZxLastMark", SAID = "ZxLastSaid";
export const FREEZE = "ZxLastFreeze";
// [Kaori-Chani] The actors of a case, a row each, the players beside the rows with half of them
// behind, and the far rows past fua_snap_cull_dist.
export const SPOTS = 10, SPOT_X = 80, SPOT_DX = 80, ROW_Y = 128, ROW_DY = 96, FAR_Y = 4096;
export const CEILING = 256, PLAYER_X = 1024, PLAYER_Y = ROW_Y + 10 * ROW_DY, MAP_SPOT = 9001;
export const spotOf = (c, k, cases = CASES) => ({ x: SPOT_X + k * SPOT_DX,
  y: (cases[c].far ? FAR_Y : ROW_Y) + c * ROW_DY, tid: 100 + c * SPOTS + k });
// [Kaori-Chani] The tics from one column's ends to the next, a missile's climb, and a freeze.
export const MORE_SCRIPT = 5;
export const GAP = 8, CLIMB = 26, FREEZE_AT = 3, FREEZE_TICS = 20, SETTLE = 105;
export const READ_TICS = SPOTS * GAP + CLIMB + STAY + SLOW + FREEZE_TICS + SETTLE;
// [Kaori-Chani] How many tics nearer to or further from T than on the server a marker may be made,
// and how far off its spot.
export const WHEN = 4, WHERE = 2;

// [Kaori-Chani] The rest takes the cases, so another lane has its own (netfirstframes.mjs).
export const spawns = (cls, flags) => `A_SpawnItemEx("${cls}", 0, 0, 0, 0, 0, 1, 0, ${flags})`;
export const said = (l) => `    TNT1 A 0 ${spawns(SAID + l, "SXF_NOCHECKPOSITION")}\n`;
export const mark = (l) => spawns(MARK + l, "SXF_NOCHECKPOSITION | SXF_CLIENTSIDE");
export const endText = (words) => words.map((w) => {
  if (LETTERS.includes(w)) return `${said(w)}    TNT1 A 0 ${mark(w)}\n`;
  if (w.endsWith(":")) return `  ${w}\n`;
  return w === "Stop" ? "    Stop\n" : `    TNT1 A 0 ${w}\n`;
}).join("");

export const DIES = { monster: "Monster\n  +NOBLOOD", barrel: "+SOLID\n  +SHOOTABLE\n  +NOBLOOD",
  fresh: "Monster\n  +NOBLOOD" };
// [MGOOOOOO] With a line of the case's own, as a variable its frames count by.
const looks = ({ kind, own = "" }) => own + (DIES[kind]
  ? `  Radius 16\n  Height 32\n  Health 10\n  ${DIES[kind]}`
  : (kind === "shot") ? "  Projectile\n  Radius 6\n  Height 8\n  Speed 10\n  Damage 0"
    : "  +NOBLOCKMAP\n  +NOGRAVITY");
// [Kaori-Chani] A puff and a trail end in their Spawn, the others in their Death.
const starts = ({ kind, start }) => start ?? (DIES[kind] ? "    BAL1 A -1\n    Stop\n  Death:\n"
  : (kind === "shot") ? "    BAL1 AB 4\n    Loop\n  Death:\n" : "    BAL1 A 2\n");
const lasting = (name, flag) => `Actor ${name}\n{\n  +${flag}\n  +NOINTERACTION\n`
  + "  +NOTIMEFREEZE\n  States\n  {\n  Spawn:\n    TNT1 A 3000\n    Stop\n  }\n}\n";
export const lastText = (c) => `${said(TIMED)}    BAL1 C ${STAY} ${mark(TIMED)}
    ${c.last ?? `BAL1 D ${STAY}`}
${endText(c.end)}`;
export const decorateOf = (cases, text) => cases.map((c, i) => `Actor ${NAME}${i} ${ED_NUM + i}
{
${looks(c)}${c.props ?? ""}
  States
  {
  Spawn:
${starts(c)}${text(c)}  }
}
`).join("") + [TIMED, ...LETTERS].map((l) => lasting(MARK + l, "CLIENTSIDEONLY")
  + lasting(SAID + l, "SERVERSIDEONLY")).join("")
  + `Actor ${FREEZE} : PowerTimeFreezer\n{\n  Powerup.Duration ${FREEZE_TICS}\n}\n`;

export const PCD_SPAWN = 149;
const push = (...v) => v.flatMap((n) => [PCD.PUSHNUMBER, n]);
// [Kaori-Chani] One actor's end begun: killed, a fresh one on its spawn tic, fired up at the
// ceiling, or made there.
export function endCode(c, k, cases = CASES) {
  const { x, y, tid } = spotOf(c, k, cases), { kind } = cases[c];
  const spawn = (z, as) => [...push(c, x * 65536, y * 65536, z * 65536, as, 0), PCD_SPAWN,
    PCD.DROP];
  const kill = callSpecial(SPECIAL.Thing_Destroy, [tid, 0]);
  if (DIES[kind]) return (kind === "fresh") ? [...spawn(0, tid), ...kill] : kill;
  if (kind === "shot") return [...push(tid, c, 0, 0, 80, 0, 0), PCD.SPAWNPROJECTILE];
  if (kind === "puff")
    return [...callFunc(ACSF.LineAttack, [tid, 0, 16384, 1, c]), PCD.DROP];
  return spawn(64, 0);
}
const columns = (cases, freezes) => [...Array.from({ length: SPOTS }, (_, k) => [
  ...cases.flatMap((_c, c) => endCode(c, k, cases)),
  ...(freezes && (k === FREEZE_AT) ? [...callFunc(ACSF.SetActivatorToPlayer, [0]), PCD.DROP,
    ...push(cases.length, 1), PCD.GIVEINVENTORY] : []), PCD.DELAYDIRECT, GAP]).flat(),
PCD.TERMINATE];
const removal = (after) => [PCD.DELAYDIRECT, after, ...callSpecial(SPECIAL.Thing_Remove, [0]),
  PCD.TERMINATE];
export const scriptsOf = (cases) => [columns(cases, false), removal(CUT_AT), removal(CUT_LATE),
  columns(cases, true)].map((code, i) => ({ number: i + 1, type: SCRIPT.CLOSED, code }));

// [MGOOOOOO] `more` is the code of scripts past those here, for a case's own frames to start.
// [Kaori-Chani] And `others` any other actor a case needs (netlapframes.mjs).
export function buildFramesPk3(cases = CASES, text = lastText, more = [], others = "") {
  const m = new UdmfMap();
  m.room(0, 0, 1280, FAR_Y + ROW_Y + cases.length * ROW_DY, { heightfloor: 0,
    heightceiling: CEILING, texturefloor: "FLOOR4_8", textureceiling: "CEIL3_5", lightlevel: 192 },
  () => ({ side: { texturemiddle: "STARTAN2" } }));
  m.thing({ x: PLAYER_X, y: PLAYER_Y, angle: 90, type: 1 });
  addPlayerStarts(m, [64, 128, -64].map((dy) => [PLAYER_X, PLAYER_Y + dy]));
  for (const [c, { kind }] of cases.entries()) {
    for (let k = 0; !["trail", "fresh"].includes(kind) && (k < SPOTS); k++) {
      const { x, y, tid } = spotOf(c, k, cases);
      m.thing({ x, y, angle: 0, id: tid, ...(DIES[kind] ? { type: ED_NUM + c }
        : { type: MAP_SPOT, height: 16 }) });
    }
  }
  const strings = [...cases.map((_, i) => NAME + i), FREEZE];
  const scripts = [...scriptsOf(cases), ...more.map((code, i) => ({ number: MORE_SCRIPT + i,
    type: SCRIPT.CLOSED, code: code(strings) }))];
  const behavior = acsScripts(scripts, strings);
  return pk3([{ name: "maps/MAP01.wad", data: wad(mapLumps("MAP01", m, { behavior })) },
    { name: "decorate.txt", data: decorateOf(cases, text) + others }]);
}

// [Kaori-Chani] The markers of the classes named `prefix` at each case's spots, as [letter, z]
// from the lowest letter, and how many stand off every spot.
// [MGOOOOOO] Those of a letter in a case's `side` stand that far along from its spot, and on a lossy link others of one that `flies` anywhere on that tic's way, as the record that sent it off may be lost.
export function marksAt(rows, prefix, cases = CASES, lossy = false) {
  const at = cases.map(() => Array.from({ length: SPOTS }, () => []));
  let off = 0;
  for (const r of rows || []) {
    const letter = String(r.c).startsWith(prefix) ? r.c.slice(prefix.length) : null;
    if (![TIMED, ...LETTERS].includes(letter)) continue;
    const c = cases.findIndex((_, i) => Math.abs(r.y - spotOf(i, 0, cases).y) <= WHERE);
    const x = SPOT_X + (cases[c]?.side?.[letter] ?? 0), k = Math.round((r.x - x) / SPOT_DX);
    const way = (lossy && (letter !== TIMED) && (cases[c]?.side?.[letter] === undefined)) ? cases[c]?.flies ?? 0 : 0;
    const past = r.x - (x + k * SPOT_DX);
    if (!at[c]?.[k] || (past < -WHERE) || (past > WHERE + way)) off++;
    else at[c][k] = [...at[c][k], [letter, r.z]].sort();
  }
  return { at, off };
}
const lettersOf = (marks) => marks.map(([l]) => l).filter((l) => l !== TIMED).join("");
const timedOf = (marks) => marks.filter(([l]) => l === TIMED);

const invalid = (f) => `${f}, so the fixture is invalid`;
// [Kaori-Chani] The spots of every case with a case's frames, whose ways are drawn alike.
const drawnAlike = (at, cases, c) => at.filter((_, i) =>
  (cases[i].death ?? cases[i].end) === (cases[c].death ?? cases[c].end)).flat();
// [Kaori-Chani] The server's faults: an actor still there, a way none can go or none of its kinds
// went, no marker for a timed frame, and a marker only a client makes.
export function serverFaults(rows, cases = CASES) {
  const { at, off } = marksAt(rows, SAID, cases), faults = [];
  const left = (rows || []).filter((r) => /^ZxLast\d/.test(r.c) && (r.sprite !== "TNT1A")).length;
  if (left) faults.push(invalid(`${left} actors are left`));
  if (off) faults.push(invalid(`${off} of its markers stand off the spots`));
  for (const [c, { name, ways }] of cases.entries()) {
    const odd = at[c].filter((s) => (timedOf(s).length !== 1) || !ways.includes(lettersOf(s)));
    if (odd.length) faults.push(invalid(`${odd.length} of the ${name} case went by `
      + `"${odd[0].map(([l]) => l).join("")}"`));
    for (const w of ways.filter((x) => !drawnAlike(at, cases, c)
      .some((s) => lettersOf(s) === x)))
      faults.push(invalid(`no ${name} case went by "${w}", nor any like it`));
  }
  if ((rows || []).some((r) => String(r.c).startsWith(MARK)))
    faults.push(invalid("it made a marker, which only a client makes"));
  return faults;
}

// [Kaori-Chani] The tics later than the server's each marker of a spot was made, both told from
// the T of `by` and `bySaids`, its own unless told.
// [MGOOOOOO] Those of one letter go in pairs from the lowest, as an actor that climbs a lap leaves each further up.
export const lateness = (marks, saids, by = marks, bySaids = saids) => {
  const t = timedOf(by)[0], ts = timedOf(bySaids)[0];
  const heights = (list, l) => list.filter(([s]) => s === l).map(([, z]) => z).sort((p, q) => p - q);
  return !t || !ts ? [] : [...new Set(marks.map(([l]) => l))].filter((l) => l !== TIMED).flatMap((l) => {
    const own = heights(saids, l);
    return heights(marks, l).slice(0, own.length).map((z, i) => (t[1] - z) - (ts[1] - own[i]));
  });
};
// [Kaori-Chani] The case whose T times a case's markers: a far one's is its kind's near one, as a
// far Death's first record can be told long after its timed frame.
const timedBy = (c, cases) => (cases[c].far ? cases.findIndex((o) => o.name === cases[c].kind) : c);
const latenessAt = (at, said, c, k, cases) => lateness(at[c][k], said[c][k],
  at[timedBy(c, cases)][k], said[timedBy(c, cases)][k]);

// [Kaori-Chani] A client's faults: each case's spots whose markers aren't the server's, by which
// it was and what they showed, those without one for the timed frame, and those made early or late.
// [Kaori-Chani] On a lossy link a `blind` case's client may make its first way's too, as it can't
// draw the jump (netrestframes.mjs) and goes on past it where the record of it is lost.
// [MGOOOOOO] Any other is right by its letters alone, a loop's laps leaving one more than once.
const madeRight = (made, ran, also) => (made === ran) || ((also !== "")
  && (new Set(made).size === made.length)
  && ([...made].filter((l) => ran.includes(l) || !also.includes(l)).join("") === ran));
// [MGOOOOOO] And the laps more a randomly lossy link's client may make of a loop's letter till word of its end comes again.
export const LAPS_ON = 5;
const ranOn = (made, ran, letter, most) => made.startsWith(ran) && (made.length <= ran.length + most)
  && [...made.slice(ran.length)].every((l) => l === letter);
// [MGOOOOOO] `when` tics at most, for a link that resends what it lost.
export function clientFaults(rows, server, cases = CASES, lossy = false, when = WHEN, lapsOn = lossy ? LAPS_ON : 0) {
  const { at, off } = marksAt(rows, MARK, cases, lossy), faults = [];
  for (const [c, { name, shown, blind, runsOn, ways }] of cases.entries()) {
    const wrong = new Map();
    for (const [k, saids] of server.at[c].entries()) {
      const add = (key) => wrong.set(key, [...(wrong.get(key) ?? []), k]);
      const made = lettersOf(at[c][k]), ran = shown ?? lettersOf(saids);
      const n = timedOf(at[c][k]).length;
      if (n !== 1) add(`${n} for the timed frame`);
      if (!madeRight(made, ran, (blind && lossy) ? ways[0] : "") && !(runsOn && ranOn(made, ran, runsOn, lapsOn)))
        add(`"${made}" where the server ran "${ran}"`);
      const worst = Math.max(0, ...latenessAt(at, server.at, c, k, cases).map(Math.abs));
      if (worst > when) add(`one over ${when} tics early or late`);
    }
    for (const [key, on] of wrong) faults.push(`the ${name} case left ${key} at ${on.length} of `
      + `${SPOTS}${on.length < SPOTS ? ` (spot ${on.join(", ")})` : ""}`);
  }
  if (off) faults.push(`${off} markers stand off the spots`);
  return faults;
}

// [Kaori-Chani] How late a client's markers were, at the least and the most, and how many could be
// timed.
export function lateText(rows, server, cases = CASES) {
  const { at } = marksAt(rows, MARK, cases);
  const all = at.flatMap((ks, c) => ks.flatMap((_, k) => latenessAt(at, server.at, c, k, cases)));
  return all.length ? `${all.length} timed, ${Math.min(...all).toFixed(0)} to `
    + `${Math.max(...all).toFixed(0)} tics late` : "none timed";
}

// [Kaori-Chani] FUA_LASTLOG=1 has each client log its mirrors' verdicts and record its stream, each
// file named by its role and the time, to tell a Death that never came from one it didn't run.
const LOGS = process.env.FUA_LASTLOG === "1";
async function logClients(set) {
  const at = Date.now(), files = [];
  for (const m of LOGS ? set.clients : []) {
    await cap.exec(m.c, "fua_snap_debug_jumplog 1", { quietMs: 100 });
    const text = String(await cap.exec(m.c, `fua_csnap_record lastframes-${m.role}-${at}`,
      { quietMs: 300 }));
    files.push(/writing (.+?)\s*$/m.exec(text)?.[1] ?? `${who(m)} recorded nothing`);
  }
  return files;
}

export const lossyOf = ({ loss, serverCvars }) =>
  Boolean(loss || serverCvars?.fua_snap_debug_deathloss || serverCvars?.fua_snap_debug_cut);
export async function judgeFrames(set, label, config, cases, passed, faultsOf = clientFaults) {
  const sc = set.server.c;
  await addClient(set, { role: "latejoin", lag: config.late ?? 0, loss: config.loss ?? 0,
    jitter: config.lateJitter ?? 0 });
  // [Doruk-Aksoy] By console, which reaches a joined client whatever its build starts with.
  // [Kaori-Chani] And off where the config isn't threaded, whatever the engine's default.
  for (const m of set.clients)
    await cap.exec(m.c, `fua_client_gamethread ${config.threaded ? 1 : 0}`, { quietMs: 100 });
  // [Kaori-Chani] Each frame made slow, so a client often reads two server tics before one fill.
  for (const m of config.stallUs ? set.clients : [])
    await cap.exec(m.c, `fua_debug_framestall_us ${config.stallUs}`, { quietMs: 100 });
  await cap.waitTics(sc, 35);
  if (config.loss) {
    await serverReport(set);
    await cap.exec(sc, "fua_snap_stats 600", { quietMs: 100 });
  }
  const files = await logClients(set), faults = [];
  await cap.exec(sc, `puke ${config.freeze ? 4 : 1}`, { quietMs: 100 });
  // [Kaori-Chani] What a config does to the clients as the actors end (netremakeframes.mjs).
  if (config.meanwhile) faults.push(...await config.meanwhile(set));
  await cap.waitTics(sc, READ_TICS);
  const rows = await actorRows(sc, { all: true }), server = marksAt(rows, SAID, cases);
  const times = [];
  faults.push(...serverFaults(rows, cases).map((f) => `${who(set.server)}: ${f}`));
  for (const m of set.clients) {
    const own = await actorRows(m.c, { all: true });
    faults.push(...faultsOf(own, server, cases, lossyOf(config), config.when, config.loss ? LAPS_ON : 0)
      .map((f) => `${who(m)}: ${f}`));
    times.push(`${who(m)} ${lateText(own, server, cases)}`);
  }
  for (const m of files.length ? set.clients : [])
    await cap.exec(m.c, "fua_csnap_stoprecord", { quietMs: 300 });
  const told = config.loss ? `; ${(await endsReport(set)).text}` : "";
  if (config.loss) await cap.exec(sc, "fua_snap_stats 0", { quietMs: 100 });
  const r = result(label, faults, passed);
  return { ...r, line: `${r.line}; ${times.join("; ")}${told}`
    + `${files.map((f) => `; ${f}`).join("")}` };
}
export const judgeNetplay = (set, label, { config = {} } = {}) => judgeFrames(set, label, config,
  CASES, `each client made the last effects of ${CASES.length * SPOTS} actors once, and none of a `
    + "removed one's");

const level3 = { ...SNAP_SERVER_CVARS, fua_snap_nolegacy: 3 }, both = { players: 1, observers: 1 };
export const CONFIGS = [
  { name: "snap3", ...both, serverCvars: level3 },
  // [Kaori-Chani] The tics on the game thread, so a frame may read two records of an actor at once.
  { name: "snap3threaded", ...both, threaded: true, serverCvars: level3 },
  { name: "snap3freeze", ...both, freeze: true, serverCvars: level3 },
  { name: "snap3reset", ...both,
    serverCvars: { ...level3, survival: 1, sv_survivalcountdowntime: 600 } },
  { name: "snap3ping100", ...both, lag: "100", late: 100, serverCvars: level3 },
  { name: "snap3ping100loss", ...both, lag: "100", late: 100, loss: "5", serverCvars: level3 },
  // [Kaori-Chani] Each Death's first copy lost, with whatever went beside it.
  { name: "snap3ping100deathloss", ...both, lag: "100", late: 100,
    serverCvars: { ...level3, fua_snap_debug_deathloss: 1 } },
];

runScenarioIfMain(import.meta.url, () => ({ name: "netlastframes", wad: buildFramesPk3(),
  maps: ["MAP01"], configs: CONFIGS, judgeNetplay }), compareNetplay);
