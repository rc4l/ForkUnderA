// [Kaori-Chani] A caller whose See states each run a { } block that spawns a client-side marker and
// names two scripts, one server-only and one CLIENTSIDE: exit 0 when no client runs the server-only
// one and each runs the CLIENTSIDE one once for each block the server's caller runs.
//
// usage:  node scenarios/netmirrorscripts.mjs
import { UdmfMap, wad, mapLumps, pk3 } from "../src/udmf.mjs";
import { acsScripts, callSpecial, PCD, SCRIPT, SCRIPTF } from "../src/acs.mjs";
import { SPECIAL } from "../src/doomnums.mjs";
import { runScenarioIfMain, compareNetplay } from "../src/template.mjs";
import * as cap from "../src/capture.mjs";
import { addPlayerStarts, actorRows, who, result } from "../src/netacs.mjs";
import { SNAP_SERVER_CVARS, LEGACY_SERVER_CVARS } from "../src/netplay.mjs";

export const CALLER = "ZxScriptCaller", CALLER_ED = 20480, CALLER_TID = 26;
export const MARK = "ZxScriptMark";
// [Kaori-Chani] The named scripts each block calls, and the line each logs where it runs.
export const SERVER_ONLY = "ZxServerOnly", CLIENT_SIDE = "ZxClientSide";
export const LOG = { [SERVER_ONLY]: "zxrun serveronly", [CLIENT_SIDE]: "zxrun clientside" };
// [Kaori-Chani] The blocks the caller's See runs, and the tics each stands.
export const BLOCKS = 4, BLOCK_TICS = 10;
// [Kaori-Chani] The server's tics from the puke to the read: the wake, the blocks and a margin.
export const READ_TICS = 35 + BLOCKS * BLOCK_TICS + 35;
export const ROOM = [1024, 1024], CALLER_SPOT = [256, 512];

const block = `    TROO A ${BLOCK_TICS} { A_SpawnItemEx("${MARK}", 0, 0, 0, 0, 0, 0, 0, `
  + `SXF_NOCHECKPOSITION | SXF_CLIENTSIDE); ACS_NamedExecute("${SERVER_ONLY}", 0); `
  + `ACS_NamedExecute("${CLIENT_SIDE}", 0); }\n`;

// [Kaori-Chani] The caller wakes on a puke, runs its blocks once and holds; the marker lasts past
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
${block.repeat(BLOCKS)}    TROO A -1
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

export const STRINGS = [LOG[SERVER_ONLY], LOG[CLIENT_SIDE]];
const logLine = (i) => [PCD.BEGINPRINT, PCD.PUSHNUMBER, i, PCD.PRINTSTRING, PCD.ENDLOG,
  PCD.TERMINATE];

// [Kaori-Chani] Script 1, puked on the server, wakes the caller; the named two only log.
export const SCRIPTS = [
  { number: 1, type: SCRIPT.CLOSED,
    code: [...callSpecial(SPECIAL.Thing_Activate, [CALLER_TID]), PCD.TERMINATE] },
  { name: SERVER_ONLY, type: SCRIPT.CLOSED, code: logLine(0) },
  { name: CLIENT_SIDE, type: SCRIPT.CLOSED, flags: SCRIPTF.CLIENTSIDE, code: logLine(1) },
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
  return { serverOnly: n(LOG[SERVER_ONLY]), clientSide: n(LOG[CLIENT_SIDE]) };
}

export const markCount = (rows) => (rows || []).filter((r) => r.c === MARK).length;

// [Kaori-Chani] The server's faults: the server-only script not once a block, or anything only a
// client does.
export function serverFaults(runs, marks) {
  const faults = [];
  if (runs.serverOnly !== BLOCKS)
    faults.push(`it ran ${SERVER_ONLY} ${runs.serverOnly} times, not once for each of `
      + `${BLOCKS} blocks`);
  if (runs.clientSide)
    faults.push(`it ran ${CLIENT_SIDE} ${runs.clientSide} times, which only a client runs`);
  if (marks) faults.push(`it made ${marks} ${MARK}, which only a client makes`);
  return faults;
}

// [Kaori-Chani] A client's faults against the server's `blocks`: no marker, so no block ran there;
// the server-only script run at all; the CLIENTSIDE one not once a block.
export function clientFaults(runs, marks, blocks) {
  const faults = [];
  if (!marks) faults.push(`it shows no ${MARK}, so no block ran there`);
  if (runs.serverOnly)
    faults.push(`it ran the server-only ${SERVER_ONLY} ${runs.serverOnly} times`);
  if (runs.clientSide !== blocks)
    faults.push(`it ran ${CLIENT_SIDE} ${runs.clientSide} times, not once for each of the server's `
      + `${blocks} blocks`);
  return faults;
}

export async function judgeNetplay(set, label) {
  const sc = set.server.c;
  const heard = [set.server, ...set.clients].map((m) => [m, cap.listen(m.c)]);
  await cap.exec(sc, "puke 1", { quietMs: 100 });
  await cap.waitTics(sc, READ_TICS);
  const runs = new Map(heard.map(([m, h]) => {
    const text = h.text();
    h.off();
    return [m, runCounts(text)];
  }));
  const server = runs.get(set.server);
  const faults = serverFaults(server, markCount(await actorRows(sc, { all: true })))
    .map((f) => `${who(set.server)}: ${f}`);
  const named = [];
  for (const m of set.clients) {
    const marks = markCount(await actorRows(m.c, { all: true }));
    faults.push(...clientFaults(runs.get(m), marks, server.serverOnly)
      .map((f) => `${who(m)}: ${f}`));
    named.push(`${who(m)} ${runs.get(m).serverOnly}/${runs.get(m).clientSide}, ${marks} markers`);
  }
  const r = result(label, faults, `no client runs ${SERVER_ONLY}, and each runs ${CLIENT_SIDE} `
    + "once a block");
  return { ...r, line: `${r.line}; server-only/CLIENTSIDE runs: the server `
    + `${server.serverOnly}/${server.clientSide}; ${named.join("; ")}` };
}

// [Kaori-Chani] Legacy as the control, where each client's own copy runs the blocks, then level 3.
export const CONFIGS = [
  { name: "legacy", players: 1, observers: 1, serverCvars: LEGACY_SERVER_CVARS },
  { name: "snap3", players: 1, observers: 1,
    serverCvars: { ...SNAP_SERVER_CVARS, fua_snap_nolegacy: 3 } },
];

runScenarioIfMain(import.meta.url, () => ({ name: "netmirrorscripts", wad: buildScriptsPk3(),
  maps: ["MAP01"], configs: CONFIGS, judgeNetplay }), compareNetplay);
