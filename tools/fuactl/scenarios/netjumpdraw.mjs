// [Kaori-Chani] Five monsters whose rounds each draw A_Jump to a branch: exit 0 when each client
// makes one marker for each branch the server took, and at level 3 each mirror draws for every
// jumper and picks as the server's for the same tic and call.
//
// usage:  node scenarios/netjumpdraw.mjs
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

export const JUMPER_TID = 27;
// [Kaori-Chani] The rounds, six tics each whether they jump or not, and a lead-in long enough for
// the report window to open before the first.
export const ROUNDS = 24, ROUND_TICS = 6, LEAD_TICS = 350, CHANCE = 128;
// [Kaori-Chani] The tics past the rounds' end the judge waits for the server's last line.
export const MORE = 350;
export const ROOM = [1024, 1024];

// [Kaori-Chani] The lanes, each a jumper class, its round's jump and its branch's marker: a plain
// A_Jump, a random() chance, a block's returned jump, a class that spawns nothing, and a block
// whose condition rolls random(), ending in a jump that never fires as its returns must agree.
export const LANES = [
  { id: "plain", cls: "ZxJumper", ed: 20481, mark: "ZxJumpMark",
    jump: (i) => `A_Jump(${CHANCE}, "B${i}")` },
  { id: "chance", cls: "ZxJumpChance", ed: 20482, mark: "ZxJumpChanceMark",
    jump: (i) => `A_Jump(random(64, 192), "B${i}")` },
  { id: "block", cls: "ZxJumpBlock", ed: 20483, mark: "ZxJumpBlockMark",
    jump: (i) => `{ return A_Jump(${CHANCE}, "B${i}"); }` },
  { id: "quiet", cls: "ZxJumpQuiet", ed: 20484, mark: null,
    jump: (i) => `A_Jump(${CHANCE}, "B${i}")` },
  { id: "cond", cls: "ZxJumpCond", ed: 20485, mark: "ZxJumpCondMark",
    jump: (i) => `{ if (random(0, 1)) { return A_Jump(256, "B${i}"); } `
      + `return A_Jump(0, "B${i}"); }` },
];
export const laneSpot = (k) => [256, 320 + 128 * k];

// [Kaori-Chani] The server-only scripts the plain jumper starts and each lane's branch runs, and
// the line each logs.
export const START = "ZxJumpStart", DONE = "ZxJumpDone";
export const branchScript = (lane) => `ZxJumpBranch_${lane.id}`;
export const LOG = { [START]: "zxjump start", [DONE]: "zxjump done" };
export const branchLog = (lane) => `zxjump ${lane.id} branch`;

const after = (i) => (i + 1 < ROUNDS ? `R${i + 1}` : "Done");
const round = (lane) => (i) => `  R${i}:\n    TROO A 3 ${lane.jump(i)}\n    TROO B 3\n`;
const spawn = (lane) => (lane.mark ? ` A_SpawnItemEx("${lane.mark}", 0, 0, 0, 0, 0, 0, 0, `
  + "SXF_NOCHECKPOSITION | SXF_CLIENTSIDE)" : "");
const branch = (lane) => (i) => `  B${i}:\n`
  + `    TROO C 0 ACS_NamedExecute("${branchScript(lane)}", 0)\n`
  + `    TROO C 1${spawn(lane)}\n    TROO D 5\n    Goto ${after(i)}\n`;
const each = (f) => Array.from({ length: ROUNDS }, (_, i) => f(i)).join("");
const marker = (name) => `
Actor ${name}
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

// [Kaori-Chani] A jumper wakes on a puke, waits out the lead-in, runs its rounds once and holds,
// the plain one logging the rounds' start and end.
const jumper = (lane) => {
  const logs = (script) => (lane.id === "plain" ? ` ACS_NamedExecute("${script}", 0)` : "");
  return `
Actor ${lane.cls} ${lane.ed}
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
    TROO A 0${logs(START)}
${each(round(lane))}  Done:
    TROO A 0${logs(DONE)}
    TROO A -1
    Stop
${each(branch(lane))}  }
}
`;
};

export const DECORATE = LANES.map(jumper).join("")
  + LANES.filter((l) => l.mark).map((l) => marker(l.mark)).join("");

export const STRINGS = [LOG[START], LOG[DONE], ...LANES.map(branchLog)];
const logLine = (i) => [PCD.BEGINPRINT, PCD.PUSHNUMBER, i, PCD.PRINTSTRING, PCD.ENDLOG,
  PCD.TERMINATE];

// [Kaori-Chani] Script 1, puked on the server, wakes the jumpers; the named ones only log.
export const SCRIPTS = [
  { number: 1, type: SCRIPT.CLOSED,
    code: [...callSpecial(SPECIAL.Thing_Activate, [JUMPER_TID]), PCD.TERMINATE] },
  { name: START, type: SCRIPT.CLOSED, code: logLine(0) },
  { name: DONE, type: SCRIPT.CLOSED, code: logLine(1) },
  ...LANES.map((l, k) => ({ name: branchScript(l), type: SCRIPT.CLOSED, code: logLine(2 + k) })),
];

export function buildJumpMap() {
  const m = new UdmfMap();
  m.room(0, 0, ROOM[0], ROOM[1], { heightfloor: 0, heightceiling: 256, texturefloor: "FLOOR4_8",
    textureceiling: "CEIL3_5", lightlevel: 192 }, () => ({ side: { texturemiddle: "STARTAN2" } }));
  m.thing({ x: 640, y: 512, angle: 180, type: 1 });
  addPlayerStarts(m, [[640, 384], [640, 640], [768, 512]]);
  LANES.forEach((l, k) => m.thing({ x: laneSpot(k)[0], y: laneSpot(k)[1], angle: 0, type: l.ed,
    id: JUMPER_TID, dormant: true }));
  return m;
}

export function buildJumpPk3() {
  const behavior = acsScripts(SCRIPTS, STRINGS);
  return pk3([
    { name: "maps/MAP01.wad", data: wad(mapLumps("MAP01", buildJumpMap(), { behavior })) },
    { name: "decorate.txt", data: DECORATE },
  ]);
}

// [Kaori-Chani] How often a machine's console shows a line.
export const lineCount = (text, line) => String(text || "").split(line).length - 1;

export const markCount = (rows, mark) => (rows || []).filter((r) => r.c === mark).length;

// [Kaori-Chani] Each lane's branches in the server's console, by lane id.
export const branchesOf = (text) => Object.fromEntries(LANES.map((l) =>
  [l.id, lineCount(text, branchLog(l))]));

// [Kaori-Chani] The [snap] mirror spawns lines in a client's log: how many, and their jump and
// resync records summed.
export function mirrorRecords(log) {
  const line = new RegExp(String.raw`\[snap\] mirror spawns: \d+ actions, \d+ spawned, `
    + String.raw`\d+ tics owed \| records: (\d+) jump, (\d+) resync`, "g");
  const r = { lines: 0, jump: 0, resync: 0 };
  for (const m of String(log || "").matchAll(line)) {
    r.lines += 1;
    r.jump += Number(m[1]);
    r.resync += Number(m[2]);
  }
  return r;
}

// [Kaori-Chani] The server's faults: the rounds not run once through, a lane with no branch to
// judge by, or a marker, which only a client makes.
export function serverFaults(text, rows) {
  const faults = [];
  if (lineCount(text, LOG[START]) !== 1 || lineCount(text, LOG[DONE]) !== 1)
    faults.push(`it logged ${lineCount(text, LOG[START])} starts and ${lineCount(text, LOG[DONE])}`
      + " ends of the rounds, not one each");
  const branches = branchesOf(text);
  for (const l of LANES) {
    if (!branches[l.id])
      faults.push(`its ${l.id} lane's ${ROUNDS} rounds took no branch, so nothing was judged`);
    const marks = l.mark ? markCount(rows, l.mark) : 0;
    if (marks) faults.push(`it made ${marks} ${l.mark}, which only a client makes`);
  }
  return faults;
}

// [Kaori-Chani] A client's faults: not one marker for each of a marking lane's server branches.
export function clientFaults(rows, branches) {
  return LANES.filter((l) => l.mark && markCount(rows, l.mark) !== branches[l.id])
    .map((l) => `it made ${markCount(rows, l.mark)} ${l.mark} for the server's `
      + `${branches[l.id]} ${l.id} branches`);
}

// [Kaori-Chani] A level-3 client's fault in the rounds' window: no mirror spawns line, while a jump
// record is none, as one arriving before the mirror drew loses nothing.
export function recordFaults(rec) {
  return rec.lines ? [] : ["it wrote no [snap] mirror spawns line over the rounds"];
}

// [Kaori-Chani] `command` on every client, then until each has written a report past it, and a
// second more for the report's last lines, as a busy client prints late.
async function reportNow(set, command) {
  const from = new Map(set.clients.map((m) => [m, readEngineLog(m.inst).length]));
  for (const m of set.clients) await cap.exec(m.c, command, { quietMs: 120 });
  const unreported = () => set.clients.some((m) =>
    !/\[snap\] /.test(readEngineLog(m.inst).slice(from.get(m))));
  for (let t = 0; t < MORE && unreported(); t += 5) await cap.waitTics(set.server.c, 5);
  await cap.waitTics(set.server.c, 35);
}

// [Kaori-Chani] Whether a config is level 3 with the snapshot on, read as numbers, as --matrix
// gives strings and may set the level over the legacy config.
export const isSnap3 = (config) => Number(config?.serverCvars?.fua_snap_nolegacy) === 3
  && Number(config?.serverCvars?.fua_snap ?? 1) !== 0;

// [Kaori-Chani] FUA_JUMPLOG=1 turns on every machine's draw log (fua_snap_debug_jumplog) and saves
// its [jumpdraw] lines, a file a machine, named on the result line.
export const JUMPLOG = process.env.FUA_JUMPLOG === "1";

// [Kaori-Chani] A log's draw lines alone.
export const jumpLines = (text) => String(text || "").split(/\r?\n/)
  .filter((l) => l.includes("[jumpdraw]"));

// [Kaori-Chani] A log's synced draws on one side, "server" or "mirror", each its id, tic, call
// and pick, the clock lines left out.
export function drawsOf(text, side) {
  const line = new RegExp(String.raw`\[jumpdraw\] ${side} id (\d+) tic (-?\d+) call (\d+) `
    + String.raw`pick (-?\d+)`, "g");
  return [...String(text || "").matchAll(line)]
    .map((m) => ({ id: Number(m[1]), tic: Number(m[2]), call: Number(m[3]), pick: Number(m[4]) }));
}

export const drawKey = (d) => `${d.id}/${d.tic}/${d.call}`;
const idsOf = (draws) => [...new Set(draws.map((d) => d.id))];

// [Kaori-Chani] The server's faults: not one draw a round from each lane's jumper, as where a
// lane's jump is not synced or the draw log is off.
export function serverDrawFaults(draws) {
  const want = LANES.length * ROUNDS;
  const faults = [];
  if (draws.length !== want)
    faults.push(`it logged ${draws.length} synced draws for its ${LANES.length} lanes' `
      + `${ROUNDS} rounds, not ${want}`);
  if (idsOf(draws).length !== LANES.length)
    faults.push(`its draws came from ${idsOf(draws).length} jumpers, not ${LANES.length}`);
  return faults;
}

// [Kaori-Chani] A mirror's faults against the server's draws: a pick unlike the server's for the
// same id, tic and call, a draw where the server drew nothing, or a jumper it never drew for.
export function drawFaults(mirror, server) {
  const picks = new Map(server.map((d) => [drawKey(d), d.pick]));
  const wrong = mirror.filter((d) => picks.has(drawKey(d)) && picks.get(drawKey(d)) !== d.pick);
  const stray = mirror.filter((d) => !picks.has(drawKey(d)));
  const drew = new Set(idsOf(mirror));
  const missing = idsOf(server).filter((id) => !drew.has(id));
  const faults = [];
  if (wrong.length)
    faults.push(`${wrong.length} of its ${mirror.length} draws picked unlike the server's, `
      + `first ${drawKey(wrong[0])}`);
  if (stray.length)
    faults.push(`${stray.length} of its draws fell on a tic the server drew nothing, `
      + `first ${drawKey(stray[0])}`);
  if (missing.length)
    faults.push(`it never drew for ${missing.length} of the server's ${idsOf(server).length} `
      + `jumpers, ids ${missing.join(", ")}`);
  return faults;
}

// [Kaori-Chani] Each machine's log length as its draw log is turned on.
async function jumpLogOn(machines) {
  const from = new Map(machines.map((m) => [m, readEngineLog(m.inst).length]));
  for (const m of machines) await cap.exec(m.c, "fua_snap_debug_jumplog 1", { quietMs: 120 });
  return from;
}

// [Kaori-Chani] Each machine's draw lines since jumpLogOn, as "who file" for the result line.
function saveJumpLogs(machines, label, from) {
  return machines.map((m, i) => {
    const file = path.join(os.tmpdir(), `fua-netjumpdraw-${label.replace(/\W+/g, "-")}-${i}.log`)
      .replace(/\\/g, "/");
    fs.writeFileSync(file, `${jumpLines(readEngineLog(m.inst).slice(from.get(m))).join("\n")}\n`);
    return `${who(m)} ${file}`;
  });
}

// [Kaori-Chani] A client's markers by marking lane, for the result line.
export const marksSeen = (rows) => LANES.filter((l) => l.mark)
  .map((l) => `${markCount(rows, l.mark)} ${l.id}`).join("/");

export async function judgeNetplay(set, label, { config } = {}) {
  const sc = set.server.c;
  const snap = isSnap3(config);
  const machines = [set.server, ...set.clients];
  // [Kaori-Chani] Level 3 always logs the draws, which it judges by.
  const logFrom = (snap || JUMPLOG) ? await jumpLogOn(machines) : null;
  const heard = cap.listen(sc);
  await cap.exec(sc, "puke 1", { quietMs: 100 });
  await cap.waitTics(sc, 35);
  // [Kaori-Chani] One report clearing what came before the rounds and one after them, none between.
  if (snap) {
    await reportNow(set, "fua_snap_stats 1");
    for (const m of set.clients) await cap.exec(m.c, "fua_snap_stats 60", { quietMs: 120 });
  }
  const faults = [];
  if (lineCount(heard.text(), LOG[START]))
    faults.push(`${who(set.server)}: the rounds began before the report window opened`);
  const end = LEAD_TICS + ROUNDS * ROUND_TICS + MORE;
  for (let t = 0; t < end && !lineCount(heard.text(), LOG[DONE]); t += 5)
    await cap.waitTics(sc, 5);
  const text = heard.text();
  heard.off();
  const branches = branchesOf(text);
  const before = new Map(set.clients.map((m) => [m, readEngineLog(m.inst).length]));
  if (snap) await reportNow(set, "fua_snap_stats 1");
  faults.push(...serverFaults(text, await actorRows(sc, { all: true }))
    .map((f) => `${who(set.server)}: ${f}`));
  const serverDraws = snap
    ? drawsOf(readEngineLog(set.server.inst).slice(logFrom.get(set.server)), "server") : [];
  if (snap) faults.push(...serverDrawFaults(serverDraws).map((f) => `${who(set.server)}: ${f}`));
  const named = [];
  for (const m of set.clients) {
    const rows = await actorRows(m.c, { all: true });
    const mine = clientFaults(rows, branches);
    let seen = `${marksSeen(rows)} markers`;
    if (snap) {
      const rec = mirrorRecords(readEngineLog(m.inst).slice(before.get(m)));
      mine.push(...recordFaults(rec));
      const draws = drawsOf(readEngineLog(m.inst).slice(logFrom.get(m)), "mirror");
      mine.push(...drawFaults(draws, serverDraws));
      seen += `, ${draws.length} draws, ${rec.jump} jump and ${rec.resync} resync records`;
      await cap.exec(m.c, `fua_snap_stats ${config.clientCvars?.fua_snap_stats ?? 0}`,
        { quietMs: 120 });
    }
    faults.push(...mine.map((f) => `${who(m)}: ${f}`));
    named.push(`${who(m)} ${seen}`);
  }
  const logs = JUMPLOG ? saveJumpLogs(machines, label, logFrom) : [];
  const r = result(label, faults, "each client makes one marker for each of the server's branches"
    + (snap ? ", and each mirror draws for every jumper and picks as the server's" : ""));
  const took = LANES.map((l) => `${branches[l.id]} ${l.id}`).join("/");
  return { ...r, line: `${r.line}; the server took ${took} of ${ROUNDS} branches; `
    + named.join("; ") + (logs.length ? `; draw logs: ${logs.join(", ")}` : "") };
}

// [Kaori-Chani] Legacy as the control, where each client's copy is told the jump, then level 3.
export const CONFIGS = [
  { name: "legacy", players: 1, observers: 1, serverCvars: LEGACY_SERVER_CVARS },
  { name: "snap3", players: 1, observers: 1,
    serverCvars: { ...SNAP_SERVER_CVARS, fua_snap_nolegacy: 3 } },
];

runScenarioIfMain(import.meta.url, () => ({ name: "netjumpdraw", wad: buildJumpPk3(),
  maps: ["MAP01"], configs: CONFIGS, judgeNetplay }), compareNetplay);
