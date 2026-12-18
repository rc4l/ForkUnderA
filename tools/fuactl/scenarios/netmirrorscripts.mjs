// [Kaori-Chani] A caller whose See states each run a { } block that spawns a client-side marker and
// starts three scripts, one server-only and two CLIENTSIDE, the second by A_ClientsideACSExecute,
// then frames that start a third CLIENTSIDE script by A_ClientsideACSExecute alone: exit 0 when no
// client runs the server-only one, each runs every CLIENTSIDE one once a server frame, and the
// server sends no start for A_ClientsideACSExecute's.
//
// usage:  node scenarios/netmirrorscripts.mjs
import fs from "node:fs";
import os from "node:os";
import path from "node:path";
import { UdmfMap, wad, mapLumps, pk3 } from "../src/udmf.mjs";
import { acsScripts, callSpecial, PCD, SCRIPT, SCRIPTF } from "../src/acs.mjs";
import { SPECIAL } from "../src/doomnums.mjs";
import { runScenarioIfMain, compareNetplay } from "../src/template.mjs";
import * as cap from "../src/capture.mjs";
import { parseCapture, commandNames, commandName, ENUMS } from "../src/netcap.mjs";
import { addPlayerStarts, actorRows, who, result } from "../src/netacs.mjs";
import { SNAP_SERVER_CVARS, LEGACY_SERVER_CVARS } from "../src/netplay.mjs";

export const CALLER = "ZxScriptCaller", CALLER_ED = 20480, CALLER_TID = 26;
export const MARK = "ZxScriptMark";
// [Kaori-Chani] The named scripts the caller starts, and the line each logs where it runs.
export const SERVER_ONLY = "ZxServerOnly", CLIENT_SIDE = "ZxClientSide";
export const BLOCK_CS = "ZxBlockClientSide", PLAIN_CS = "ZxPlainClientSide";
export const LOG = { [SERVER_ONLY]: "zxrun serveronly", [CLIENT_SIDE]: "zxrun clientside",
  [BLOCK_CS]: "zxrun blockcs", [PLAIN_CS]: "zxrun plaincs" };
// [Kaori-Chani] The blocks the caller's See runs, the plain frames after them, and the tics each
// stands.
export const BLOCKS = 4, PLAIN = 2, BLOCK_TICS = 10;
// [Kaori-Chani] The server's tics from the puke to the read: the wake, the frames and a margin.
export const READ_TICS = 35 + (BLOCKS + PLAIN) * BLOCK_TICS + 35;
export const ROOM = [1024, 1024], CALLER_SPOT = [256, 512];

const block = `    TROO A ${BLOCK_TICS} { A_SpawnItemEx("${MARK}", 0, 0, 0, 0, 0, 0, 0, `
  + `SXF_NOCHECKPOSITION | SXF_CLIENTSIDE); ACS_NamedExecute("${SERVER_ONLY}", 0); `
  + `ACS_NamedExecute("${CLIENT_SIDE}", 0); A_ClientsideACSExecute("${BLOCK_CS}"); }\n`;
const plain = `    TROO A ${BLOCK_TICS} A_ClientsideACSExecute("${PLAIN_CS}")\n`;

// [Kaori-Chani] The caller wakes on a puke, runs its frames once and holds; the marker lasts past
// the read.
export const DECORATE = `
Actor ${CALLER} ${CALLER_ED}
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
${block.repeat(BLOCKS)}${plain.repeat(PLAIN)}    TROO A -1
    Stop
  }
}

Actor ${MARK}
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

export const STRINGS = [LOG[SERVER_ONLY], LOG[CLIENT_SIDE], LOG[BLOCK_CS], LOG[PLAIN_CS]];
const logLine = (i) => [PCD.BEGINPRINT, PCD.PUSHNUMBER, i, PCD.PRINTSTRING, PCD.ENDLOG,
  PCD.TERMINATE];

// [Kaori-Chani] Script 1, puked on the server, wakes the caller; the named ones only log.
export const SCRIPTS = [
  { number: 1, type: SCRIPT.CLOSED,
    code: [...callSpecial(SPECIAL.Thing_Activate, [CALLER_TID]), PCD.TERMINATE] },
  { name: SERVER_ONLY, type: SCRIPT.CLOSED, code: logLine(0) },
  { name: CLIENT_SIDE, type: SCRIPT.CLOSED, flags: SCRIPTF.CLIENTSIDE, code: logLine(1) },
  { name: BLOCK_CS, type: SCRIPT.CLOSED, flags: SCRIPTF.CLIENTSIDE, code: logLine(2) },
  { name: PLAIN_CS, type: SCRIPT.CLOSED, flags: SCRIPTF.CLIENTSIDE, code: logLine(3) },
];

export function buildScriptsMap() {
  const m = new UdmfMap();
  m.room(0, 0, ROOM[0], ROOM[1], { heightfloor: 0, heightceiling: 256, texturefloor: "FLOOR4_8",
    textureceiling: "CEIL3_5", lightlevel: 192 }, () => ({ side: { texturemiddle: "STARTAN2" } }));
  m.thing({ x: 640, y: 512, angle: 180, type: 1 });
  addPlayerStarts(m, [[640, 384], [640, 640], [768, 512]]);
  m.thing({ x: CALLER_SPOT[0], y: CALLER_SPOT[1], angle: 0, type: CALLER_ED, id: CALLER_TID,
    dormant: true });
  return m;
}

export function buildScriptsPk3() {
  const behavior = acsScripts(SCRIPTS, STRINGS);
  return pk3([
    { name: "maps/MAP01.wad", data: wad(mapLumps("MAP01", buildScriptsMap(), { behavior })) },
    { name: "decorate.txt", data: DECORATE },
  ]);
}

// [Kaori-Chani] How often a machine's console shows each script's line.
export function runCounts(text) {
  const n = (line) => String(text || "").split(line).length - 1;
  return { serverOnly: n(LOG[SERVER_ONLY]), clientSide: n(LOG[CLIENT_SIDE]),
    blockCs: n(LOG[BLOCK_CS]), plainCs: n(LOG[PLAIN_CS]) };
}

export const markCount = (rows) => (rows || []).filter((r) => r.c === MARK).length;

// [Kaori-Chani] The server's faults: the server-only script not once a block, or anything only a
// client does.
export function serverFaults(runs, marks) {
  const faults = [];
  if (runs.serverOnly !== BLOCKS)
    faults.push(`it ran ${SERVER_ONLY} ${runs.serverOnly} times, not once for each of `
      + `${BLOCKS} blocks`);
  for (const [name, n] of [[CLIENT_SIDE, runs.clientSide], [BLOCK_CS, runs.blockCs],
    [PLAIN_CS, runs.plainCs]])
    if (n) faults.push(`it ran ${name} ${n} times, which only a client runs`);
  if (marks) faults.push(`it made ${marks} ${MARK}, which only a client makes`);
  return faults;
}

// [Kaori-Chani] A client's faults against the server's `blocks`: no marker, so no block ran there;
// the server-only script run at all; a CLIENTSIDE one not once a block or plain frame.
export function clientFaults(runs, marks, blocks) {
  const faults = [];
  if (!marks) faults.push(`it shows no ${MARK}, so no block ran there`);
  if (runs.serverOnly)
    faults.push(`it ran the server-only ${SERVER_ONLY} ${runs.serverOnly} times`);
  for (const [name, n] of [[CLIENT_SIDE, runs.clientSide], [BLOCK_CS, runs.blockCs]])
    if (n !== blocks)
      faults.push(`it ran ${name} ${n} times, not once for each of the server's ${blocks} blocks`);
  if (runs.plainCs !== PLAIN)
    faults.push(`it ran ${PLAIN_CS} ${runs.plainCs} times, not once for each of ${PLAIN} frames`);
  return faults;
}

// [Kaori-Chani] A short of a captured command's hex at a byte offset, low byte first.
const shortAt = (hex, at) => {
  const lo = parseInt(hex.slice(at * 2, at * 2 + 2), 16);
  const hi = parseInt(hex.slice(at * 2 + 2, at * 2 + 4), 16);
  return Number.isNaN(lo) || Number.isNaN(hi) ? -1 : lo | (hi << 8);
};

// [Kaori-Chani] Each client's ACSScriptExecute commands with the caller as activator, counted by
// script net id: the command's id byte, then the script's net id and the activator's, shorts.
export function callerScriptSends(lines, names, callerId) {
  const byClient = {};
  for (const l of lines) {
    if (commandName(names, l.id, l.ext) !== "SVC_ACSSCRIPTEXECUTE") continue;
    if (shortAt(l.hex, 3) !== callerId) continue;
    const scripts = (byClient[l.client] ||= {});
    const script = shortAt(l.hex, 1);
    scripts[script] = (scripts[script] || 0) + 1;
  }
  return byClient;
}

// [Kaori-Chani] The server's sends' faults: each client gets the start of the one script the
// blocks' ACS_NamedExecute runs, once a block, and no other, as A_ClientsideACSExecute sends none.
export function sendFaults(byClient, clients, callerId) {
  if (callerId < 0) return [`it lists no ${CALLER}, so its sends went uncounted`];
  const faults = [];
  const got = Object.keys(byClient);
  if (got.length !== clients)
    faults.push(`it sent ACSScriptExecute on the caller to ${got.length} of ${clients} clients`);
  for (const c of got) {
    const counts = Object.values(byClient[c]).sort((a, b) => b - a);
    if (counts.length > 1)
      faults.push(`it sent client ${c} ACSScriptExecute on the caller for ${counts.length} `
        + `scripts (${counts.join("/")}), so A_ClientsideACSExecute's starts went too`);
    else if (counts[0] !== BLOCKS)
      faults.push(`it sent client ${c} ${counts[0]} ACSScriptExecute on the caller, not one for `
        + `each of ${BLOCKS} blocks' ${CLIENT_SIDE}`);
  }
  return faults;
}

export async function judgeNetplay(set, label) {
  const sc = set.server.c;
  const capFile = path.join(os.tmpdir(), `fua-netmirrorscripts-${label.replace(/\W+/g, "-")}`
    + ".netcap").replace(/\\/g, "/");
  fs.rmSync(capFile, { force: true });
  const heard = [set.server, ...set.clients].map((m) => [m, cap.listen(m.c)]);
  await cap.exec(sc, `fua_netcap_start "${capFile}"`);
  await cap.exec(sc, "puke 1", { quietMs: 100 });
  await cap.waitTics(sc, READ_TICS);
  await cap.exec(sc, "fua_netcap_stop");
  const runs = new Map(heard.map(([m, h]) => {
    const text = h.text();
    h.off();
    return [m, runCounts(text)];
  }));
  const server = runs.get(set.server);
  const serverRows = await actorRows(sc, { all: true });
  const callerId = serverRows.find((a) => a.c === CALLER)?.netid ?? -1;
  const text = fs.existsSync(capFile) ? fs.readFileSync(capFile, "utf8") : "";
  const sends = callerScriptSends(parseCapture(text), commandNames(fs.readFileSync(ENUMS, "utf8")),
    callerId);
  const faults = [...serverFaults(server, markCount(serverRows)),
    ...sendFaults(sends, set.clients.length, callerId)].map((f) => `${who(set.server)}: ${f}`);
  const named = [];
  for (const m of set.clients) {
    const marks = markCount(await actorRows(m.c, { all: true }));
    faults.push(...clientFaults(runs.get(m), marks, server.serverOnly)
      .map((f) => `${who(m)}: ${f}`));
    named.push(`${who(m)} ${runsText(runs.get(m))}, ${marks} markers`);
  }
  const r = result(label, faults, `no client runs ${SERVER_ONLY}, each runs every CLIENTSIDE `
    + "script once a server frame, and the server sends no A_ClientsideACSExecute start");
  return { ...r, line: `${r.line}; server-only/CLIENTSIDE/block/plain runs: the server `
    + `${runsText(server)}; ${named.join("; ")}` };
}

// [Kaori-Chani] A machine's runs for the PASS and FAIL lines alike.
export const runsText = (r) => `${r.serverOnly}/${r.clientSide}/${r.blockCs}/${r.plainCs}`;

// [Kaori-Chani] Legacy as the control, where each client's own copy runs the frames, then level 3.
export const CONFIGS = [
  { name: "legacy", players: 1, observers: 1, serverCvars: LEGACY_SERVER_CVARS },
  { name: "snap3", players: 1, observers: 1,
    serverCvars: { ...SNAP_SERVER_CVARS, fua_snap_nolegacy: 3 } },
];

runScenarioIfMain(import.meta.url, () => ({ name: "netmirrorscripts", wad: buildScriptsPk3(),
  maps: ["MAP01"], configs: CONFIGS, judgeNetplay }), compareNetplay);
