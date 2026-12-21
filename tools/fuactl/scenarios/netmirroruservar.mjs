// [Kaori-Chani] Monsters whose See frames step a user variable and pass it to a server script and
// a CLIENTSIDE one, each logging it; exit 0 when at level 3 every client logs the server's values.
//
// usage:  node scenarios/netmirroruservar.mjs
import fs from "node:fs";
import os from "node:os";
import path from "node:path";
import { UdmfMap, wad, mapLumps, pk3 } from "../src/udmf.mjs";
import { acsScripts, callSpecial, PCD, SCRIPT, SCRIPTF } from "../src/acs.mjs";
import { SPECIAL } from "../src/doomnums.mjs";
import { runScenarioIfMain, compareNetplay } from "../src/template.mjs";
import * as cap from "../src/capture.mjs";
import { addPlayerStarts, actorRows, who, result } from "../src/netacs.mjs";
import { readEngineLog, SNAP_SERVER_CVARS, LEGACY_SERVER_CVARS } from "../src/netplay.mjs";

// [Kaori-Chani] FUA_JUMPLOG=1 turns on every machine's write log (fua_snap_debug_jumplog) and
// saves its lines, a file a machine, named on the result line.
export const JUMPLOG = process.env.FUA_JUMPLOG === "1";

// [Kaori-Chani] The lead-in frame, the steps after it, what each adds, and the tics each stands.
export const LEAD_TICS = 35, STEPS = 4, STEP = 3, STEP_GAP = 10;
// [Kaori-Chani] The server's tics from the puke to the judging: the wake, the frames and a margin.
export const JUDGE_TICS = 35 + LEAD_TICS + STEPS * STEP_GAP + 35;
// [Kaori-Chani] The wide stepper's array, more words than the 8 a props set once carried, and the
// last of them, the one it steps.
export const WIDE_WORDS = 12, WIDE_AT = WIDE_WORDS - 1;
// [Kaori-Chani] A budget under the widest props set's 700 bytes, so a set goes on its own size
// (B.39).
export const TIGHT_BYTES = 600;

// [Kaori-Chani] Each lane's monster, its scripts and log line, its variables and the frames that
// set them before the steps, the step itself, what a step passes, and the value before the first.
export const LANES = [
  { name: "step", actor: "ZxUvStepper", ed: 20481, tid: 27, spot: [256, 512],
    server: "ZxUvServer", client: "ZxUvClient", line: "zxuservar", vars: ["var int user_n;"],
    preset: [], set: `A_SetUserVar("user_n", user_n + ${STEP})`, read: "user_n", base: 0 },
  { name: "wide", actor: "ZxUvWide", ed: 20482, tid: 28, spot: [256, 768],
    server: "ZxUvWideServer", client: "ZxUvWideClient", line: "zxuserwide",
    vars: [`var int user_w[${WIDE_WORDS}];`],
    preset: Array.from({ length: WIDE_WORDS },
      (_, i) => `A_SetUserArray("user_w", ${i}, ${i + 1})`),
    set: `A_SetUserArray("user_w", ${WIDE_AT}, user_w[${WIDE_AT}] + ${STEP})`,
    read: `user_w[${WIDE_AT}]`, base: WIDE_WORDS },
];

// [Kaori-Chani] The line each named script logs before the number.
export const LOG = Object.fromEntries(LANES.flatMap((l) => [[l.server, `${l.line} server `],
  [l.client, `${l.line} client `]]));
// [Kaori-Chani] The values a lane's server steps log, its starting value plus each step.
export const steppedOf = (lane) => Array.from({ length: STEPS },
  (_, i) => lane.base + STEP * (i + 1));
export const ROOM = [1024, 1024];

// [Kaori-Chani] Each step sets the variable and logs it on the server, then on a client, whose
// mirror runs only the CLIENTSIDE frame, so it logs what props told it.
export const stepFrames = (lane) => `    TROO A 0 ${lane.set}
    TROO A 0 ACS_NamedExecute("${lane.server}", 0, ${lane.read})
    TROO A ${STEP_GAP} A_ClientsideACSExecute("${lane.client}", ${lane.read})
`;

// [Kaori-Chani] A lane's monster wakes on a puke, sets its variables, and holds after its steps,
// never chasing.
export const decorateOf = (lane) => `
Actor ${lane.actor} ${lane.ed}
{
  Monster
  Radius 16
  Height 56
  Health 1000
  +LOOKALLAROUND
${lane.vars.map((v) => `  ${v}\n`).join("")}  States
  {
  Spawn:
    TROO A 2 A_Look
    Loop
  See:
${lane.preset.map((p) => `    TROO A 0 ${p}\n`).join("")}    TROO A ${LEAD_TICS}
${stepFrames(lane).repeat(STEPS)}    TROO A -1
    Stop
  }
}
`;
export const DECORATE = LANES.map(decorateOf).join("");

export const STRINGS = LANES.flatMap((l) => [LOG[l.server], LOG[l.client]]);

// [Kaori-Chani] The line, then the script's first argument, the variable its frame passed.
const argLog = (i) => [PCD.BEGINPRINT, PCD.PUSHNUMBER, i, PCD.PRINTSTRING, PCD.PUSHSCRIPTVAR, 0,
  PCD.PRINTNUMBER, PCD.ENDLOG, PCD.TERMINATE];

// [Kaori-Chani] Script 1, puked on the server, wakes every lane's monster in the same tic.
export const SCRIPTS = [
  { number: 1, type: SCRIPT.CLOSED,
    code: [...LANES.flatMap((l) => callSpecial(SPECIAL.Thing_Activate, [l.tid])), PCD.TERMINATE] },
  ...LANES.flatMap((l, i) => [
    { name: l.server, type: SCRIPT.CLOSED, args: 1, code: argLog(2 * i) },
    { name: l.client, type: SCRIPT.CLOSED, flags: SCRIPTF.CLIENTSIDE, args: 1,
      code: argLog(2 * i + 1) }]),
];

export function buildUserVarMap() {
  const m = new UdmfMap();
  m.room(0, 0, ROOM[0], ROOM[1], { heightfloor: 0, heightceiling: 256, texturefloor: "FLOOR4_8",
    textureceiling: "CEIL3_5", lightlevel: 192 }, () => ({ side: { texturemiddle: "STARTAN2" } }));
  m.thing({ x: 640, y: 512, angle: 180, type: 1 });
  addPlayerStarts(m, [[640, 384], [640, 640], [768, 512]]);
  for (const l of LANES)
    m.thing({ x: l.spot[0], y: l.spot[1], angle: 0, type: l.ed, id: l.tid, dormant: true });
  return m;
}

export function buildUserVarPk3() {
  const behavior = acsScripts(SCRIPTS, STRINGS);
  return pk3([
    { name: "maps/MAP01.wad", data: wad(mapLumps("MAP01", buildUserVarMap(), { behavior })) },
    { name: "decorate.txt", data: DECORATE },
  ]);
}

// [Kaori-Chani] The values a machine's console logged for each lane's scripts, in order.
export function readsOf(text) {
  const of = (line) => [...String(text || "").matchAll(new RegExp(`${line}(-?\\d+)`, "g"))]
    .map((m) => Number(m[1]));
  return Object.fromEntries(LANES.map((l) => [l.name,
    { server: of(LOG[l.server]), client: of(LOG[l.client]) }]));
}

// [Kaori-Chani] A log's write-log lines and its writes report lines, which FUA_JUMPLOG saves.
export const writeLogLines = (text) => String(text || "").split(/\r?\n/)
  .filter((l) => l.includes("[jumpdraw]") || l.includes("[snap] mirror user writes"));

// [Kaori-Chani] A log's last [snap] mirror user writes line, or "" where it wrote none.
export function writesLineOf(text) {
  const all = String(text || "").match(/\[snap\] mirror user writes: [^\r\n]*/g);
  return all ? all[all.length - 1] : "";
}

// [Kaori-Chani] A machine's reads for the PASS and FAIL lines alike.
export const readsText = (list) => (list.length ? list.join("/") : "none");

// [Kaori-Chani] A lane's server faults: no monster listed, its steps not the ones stepped, or a
// CLIENTSIDE read, which only a client makes.
export function serverFaults(lane, reads, listed) {
  const faults = [], stepped = steppedOf(lane);
  if (!listed) faults.push(`it lists no ${lane.actor}, so nothing was stepped`);
  if (readsText(reads.server) !== readsText(stepped))
    faults.push(`${lane.name} logged ${readsText(reads.server)}, not ${readsText(stepped)}`);
  if (reads.client.length)
    faults.push(`it ran ${lane.client} ${reads.client.length} times, which only a client runs`);
  return faults;
}

// [Kaori-Chani] A lane's client faults: the server's script run, a CLIENTSIDE read not once a
// step, and where `judged`, values other than the server's.
export function clientFaults(lane, reads, server, judged) {
  const faults = [];
  if (reads.server.length) faults.push(`it ran the server's ${lane.server}`);
  if (reads.client.length !== STEPS)
    faults.push(`it read ${lane.name}'s mirror variable ${reads.client.length} times, not once `
      + `for each of ${STEPS} steps`);
  else if (judged && readsText(reads.client) !== readsText(server))
    faults.push(`it read ${lane.name}'s mirror variable as ${readsText(reads.client)}, not `
      + `${readsText(server)} as the server did`);
  return faults;
}

// [Kaori-Chani] Whether a config's client reads are judged: at level 3 with the snapshot on, which
// --matrix's level over the legacy config is not.
export const isJudged = (config) => Number(config?.serverCvars?.fua_snap_nolegacy ?? 0) >= 3
  && Number(config?.serverCvars?.fua_snap ?? 1) !== 0;

// [Kaori-Chani] One machine's reads, lane by lane, for the PASS and FAIL lines.
const lanesText = (reads, side) => LANES.map((l) => `${l.name} ${readsText(reads[l.name][side])}`)
  .join(", ");

// [Kaori-Chani] Each client reports once, its writes line counting every write since it joined,
// waited for until each has written one or two seconds have passed, then reports no more.
async function reportNow(set) {
  const from = new Map(set.clients.map((m) => [m, readEngineLog(m.inst).length]));
  for (const m of set.clients) await cap.exec(m.c, "fua_snap_stats 1", { quietMs: 120 });
  const unreported = () => set.clients.some((m) =>
    !/\[snap\] /.test(readEngineLog(m.inst).slice(from.get(m))));
  for (let t = 0; (t < 70) && unreported(); t += 5) await cap.waitTics(set.server.c, 5);
  await cap.waitTics(set.server.c, 35);
  for (const m of set.clients) await cap.exec(m.c, "fua_snap_stats 0", { quietMs: 120 });
}

// [Kaori-Chani] Each machine's write-log lines since the steps began, as "who file".
function saveWriteLogs(machines, label, from) {
  return machines.map((m, i) => {
    const file = path.join(os.tmpdir(),
      `fua-netmirroruservar-${label.replace(/\W+/g, "-")}-${i}.log`).replace(/\\/g, "/");
    const lines = writeLogLines(readEngineLog(m.inst).slice(from.get(m)));
    fs.writeFileSync(file, `${lines.join("\n")}\n`);
    return `${who(m)} ${file}`;
  });
}

export async function judgeNetplay(set, label, ctx) {
  const sc = set.server.c;
  const machines = [set.server, ...set.clients];
  const logFrom = new Map(machines.map((m) => [m, readEngineLog(m.inst).length]));
  if (JUMPLOG)
    for (const m of machines) await cap.exec(m.c, "fua_snap_debug_jumplog 1", { quietMs: 120 });
  const heard = [set.server, ...set.clients].map((m) => [m, cap.listen(m.c)]);
  await cap.exec(sc, "puke 1", { quietMs: 100 });
  await cap.waitTics(sc, JUDGE_TICS);
  await reportNow(set);
  const reads = new Map(heard.map(([m, h]) => {
    const text = h.text();
    h.off();
    return [m, readsOf(text)];
  }));
  const server = reads.get(set.server);
  const listed = new Set((await actorRows(sc, { all: true })).map((a) => a.c));
  // [Kaori-Chani] Legacy's copy runs its frames its own way, so its reads are recorded only.
  const judged = isJudged(ctx?.config);
  const faults = [];
  for (const l of LANES)
    faults.push(...serverFaults(l, server[l.name], listed.has(l.actor))
      .map((f) => `${who(set.server)}: ${f}`));
  const named = [];
  for (const m of set.clients) {
    for (const l of LANES)
      faults.push(...clientFaults(l, reads.get(m)[l.name], server[l.name].server, judged)
        .map((f) => `${who(m)}: ${f}`));
    const writes = writesLineOf(readEngineLog(m.inst).slice(logFrom.get(m)));
    named.push(`${who(m)} ${lanesText(reads.get(m), "client")} (${writes || "no writes line"})`);
  }
  const logs = JUMPLOG ? saveWriteLogs(machines, label, logFrom) : [];
  const stepped = LANES.map((l) => `${l.name} ${readsText(steppedOf(l))}`).join(", ");
  const r = result(label, faults, `the server steps its user variables, ${stepped}`
    + (judged ? ", and each client reads the same off the mirrors" : ""));
  return { ...r, line: `${r.line}; variable reads: the server ${lanesText(server, "server")}; `
    + `${named.join("; ")}${logs.length ? `; write logs: ${logs.join(", ")}` : ""}` };
}

// [Kaori-Chani] Legacy as the control, whose reads are recorded, then level 3, which is judged,
// then level 3 with a fifth of each client's packets lost, where a read can come before its set,
// and level 3 at TIGHT_BYTES.
export const CONFIGS = [
  { name: "legacy", players: 1, observers: 1, serverCvars: LEGACY_SERVER_CVARS },
  { name: "snap3", players: 1, observers: 1,
    serverCvars: { ...SNAP_SERVER_CVARS, fua_snap_nolegacy: 3 } },
  { name: "snap3loss", players: 1, observers: 1, loss: "20",
    serverCvars: { ...SNAP_SERVER_CVARS, fua_snap_nolegacy: 3 } },
  { name: "snap3tight", players: 1, observers: 1,
    serverCvars: { ...SNAP_SERVER_CVARS, fua_snap_nolegacy: 3, fua_snap_maxbytes: TIGHT_BYTES } },
];

runScenarioIfMain(import.meta.url, () => ({ name: "netmirroruservar", wad: buildUserVarPk3(),
  maps: ["MAP01"], configs: CONFIGS, judgeNetplay }), compareNetplay);
