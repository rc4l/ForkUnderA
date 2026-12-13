// [Kaori-Chani] A monster woken on a puke whose See frames read its target: once on the server by
// a server script, then by a CLIENTSIDE script A_ClientsideACSExecute starts on each frame, each
// doing SetActivatorToTarget and logging the player it found, -1 for none. Exit 0 when the server
// reads its player, and at level 3 every client reads that same player once a frame off the mirror.
//
// usage:  node scenarios/netmirrortarget.mjs
import { UdmfMap, wad, mapLumps, pk3 } from "../src/udmf.mjs";
import { acsScripts, callFunc, callSpecial, PCD, SCRIPT, SCRIPTF } from "../src/acs.mjs";
import { SPECIAL } from "../src/doomnums.mjs";
import { runScenarioIfMain, compareNetplay } from "../src/template.mjs";
import * as cap from "../src/capture.mjs";
import { addPlayerStarts, actorRows, who, result } from "../src/netacs.mjs";
import { SNAP_SERVER_CVARS, LEGACY_SERVER_CVARS } from "../src/netplay.mjs";

export const HUNTER = "ZxTargetHunter", HUNTER_ED = 20481, HUNTER_TID = 27;
// [Kaori-Chani] The named scripts its frames start, and the line each logs before the number.
export const SERVER_READ = "ZxServerRead", CLIENT_READ = "ZxClientRead";
export const LOG = { [SERVER_READ]: "zxtarget server ", [CLIENT_READ]: "zxtarget client " };
// [Kaori-Chani] EACSFunctions' SetActivatorToTarget in p_acs.cpp, which takes a TID, 0 for self.
export const ACSF_SET_ACTIVATOR_TO_TARGET = 13;
// [Kaori-Chani] The lead-in frame, the reading frames after it, and the tics each stands.
export const LEAD_TICS = 35, READS = 4, READ_GAP = 10;
// [Kaori-Chani] The server's tics from the puke to the judging: the wake, the frames and a margin.
export const JUDGE_TICS = 35 + LEAD_TICS + READS * READ_GAP + 35;
export const ROOM = [1024, 1024], HUNTER_SPOT = [256, 512];

// [Kaori-Chani] The hunter wakes on a puke and holds after its frames, never chasing, so its
// target stays the player A_Look found.
export const DECORATE = `
Actor ${HUNTER} ${HUNTER_ED}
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
    TROO A ${LEAD_TICS} ACS_NamedExecute("${SERVER_READ}", 0)
${`    TROO A ${READ_GAP} A_ClientsideACSExecute("${CLIENT_READ}")\n`.repeat(READS)}    TROO A -1
    Stop
  }
}
`;

export const STRINGS = [LOG[SERVER_READ], LOG[CLIENT_READ]];

// [Kaori-Chani] The activator moved to its target, then the line and PlayerNumber, which is -1
// where SetActivatorToTarget found none and the activator stayed the hunter.
const readLog = (i) => [...callFunc(ACSF_SET_ACTIVATOR_TO_TARGET, [0]), PCD.DROP,
  PCD.BEGINPRINT, PCD.PUSHNUMBER, i, PCD.PRINTSTRING, PCD.PLAYERNUMBER, PCD.PRINTNUMBER,
  PCD.ENDLOG, PCD.TERMINATE];

// [Kaori-Chani] Script 1, puked on the server, wakes the hunter.
export const SCRIPTS = [
  { number: 1, type: SCRIPT.CLOSED,
    code: [...callSpecial(SPECIAL.Thing_Activate, [HUNTER_TID]), PCD.TERMINATE] },
  { name: SERVER_READ, type: SCRIPT.CLOSED, code: readLog(0) },
  { name: CLIENT_READ, type: SCRIPT.CLOSED, flags: SCRIPTF.CLIENTSIDE, code: readLog(1) },
];

export function buildTargetMap() {
  const m = new UdmfMap();
  m.room(0, 0, ROOM[0], ROOM[1], { heightfloor: 0, heightceiling: 256, texturefloor: "FLOOR4_8",
    textureceiling: "CEIL3_5", lightlevel: 192 }, () => ({ side: { texturemiddle: "STARTAN2" } }));
  m.thing({ x: 640, y: 512, angle: 180, type: 1 });
  addPlayerStarts(m, [[640, 384], [640, 640], [768, 512]]);
  m.thing({ x: HUNTER_SPOT[0], y: HUNTER_SPOT[1], angle: 0, type: HUNTER_ED, id: HUNTER_TID,
    dormant: true });
  return m;
}

export function buildTargetPk3() {
  const behavior = acsScripts(SCRIPTS, STRINGS);
  return pk3([
    { name: "maps/MAP01.wad", data: wad(mapLumps("MAP01", buildTargetMap(), { behavior })) },
    { name: "decorate.txt", data: DECORATE },
  ]);
}

// [Kaori-Chani] The player numbers a machine's console logged for each script, in order.
export function readsOf(text) {
  const of = (line) => [...String(text || "").matchAll(new RegExp(`${line}(-?\\d+)`, "g"))]
    .map((m) => Number(m[1]));
  return { server: of(LOG[SERVER_READ]), client: of(LOG[CLIENT_READ]) };
}

// [Kaori-Chani] The server's faults: no hunter listed, its own read not once or not a player, or
// a CLIENTSIDE read, which only a client makes.
export function serverFaults(reads, listed) {
  const faults = [];
  if (!listed) faults.push(`it lists no ${HUNTER}, so nothing was read`);
  if (reads.server.length !== 1)
    faults.push(`it read the hunter's target ${reads.server.length} times, not once`);
  else if (reads.server[0] < 0)
    faults.push("its hunter has no player as its target, so the fixture woke on nothing");
  if (reads.client.length)
    faults.push(`it ran ${CLIENT_READ} ${reads.client.length} times, which only a client runs`);
  return faults;
}

// [Kaori-Chani] A client's faults: the server's script run, a CLIENTSIDE read not once a frame,
// and where `judged`, a read other than the server's player.
export function clientFaults(reads, player, judged) {
  const faults = [];
  if (reads.server.length) faults.push(`it ran the server's ${SERVER_READ}`);
  if (reads.client.length !== READS)
    faults.push(`it read the mirror's target ${reads.client.length} times, not once for each `
      + `of ${READS} frames`);
  const wrong = reads.client.filter((n) => n !== player);
  if (judged && wrong.length)
    faults.push(`it read the mirror's target as ${readsText(reads.client)}, not player `
      + `${player} as the server did`);
  return faults;
}

// [Kaori-Chani] Whether a config's client reads are judged: at level 3 with the snapshot on, which
// --matrix's level over the legacy config is not.
export const isJudged = (config) => Number(config?.serverCvars?.fua_snap_nolegacy ?? 0) >= 3
  && Number(config?.serverCvars?.fua_snap ?? 1) !== 0;

// [Kaori-Chani] A machine's reads for the PASS and FAIL lines alike.
export const readsText = (list) => (list.length ? list.join("/") : "none");

export async function judgeNetplay(set, label, ctx) {
  const sc = set.server.c;
  const heard = [set.server, ...set.clients].map((m) => [m, cap.listen(m.c)]);
  await cap.exec(sc, "puke 1", { quietMs: 100 });
  await cap.waitTics(sc, JUDGE_TICS);
  const reads = new Map(heard.map(([m, h]) => {
    const text = h.text();
    h.off();
    return [m, readsOf(text)];
  }));
  const server = reads.get(set.server);
  const listed = (await actorRows(sc, { all: true })).some((a) => a.c === HUNTER);
  const player = server.server.length ? server.server[0] : -1;
  // [Kaori-Chani] Legacy's copy never runs A_Look, so its reads are recorded rather than judged.
  const judged = isJudged(ctx?.config);
  const faults = serverFaults(server, listed).map((f) => `${who(set.server)}: ${f}`);
  const named = [];
  for (const m of set.clients) {
    faults.push(...clientFaults(reads.get(m), player, judged).map((f) => `${who(m)}: ${f}`));
    named.push(`${who(m)} ${readsText(reads.get(m).client)}`);
  }
  const r = result(label, faults, `the server reads player ${player} as its hunter's target`
    + (judged ? ", and each client the same player off the mirror once a frame" : ""));
  return { ...r, line: `${r.line}; target reads: the server ${readsText(server.server)}; `
    + `${named.join("; ")}` };
}

// [Kaori-Chani] Legacy as the control, whose reads are recorded, then level 3, which is judged.
export const CONFIGS = [
  { name: "legacy", players: 1, observers: 1, serverCvars: LEGACY_SERVER_CVARS },
  { name: "snap3", players: 1, observers: 1,
    serverCvars: { ...SNAP_SERVER_CVARS, fua_snap_nolegacy: 3 } },
];

runScenarioIfMain(import.meta.url, () => ({ name: "netmirrortarget", wad: buildTargetPk3(),
  maps: ["MAP01"], configs: CONFIGS, judgeNetplay }), compareNetplay);
