// [Kaori-Chani] A monster whose See frames step a user variable and pass it to a server script and
// a CLIENTSIDE one, each logging it; exit 0 when at level 3 every client logs the server's values.
//
// usage:  node scenarios/netmirroruservar.mjs
import { UdmfMap, wad, mapLumps, pk3 } from "../src/udmf.mjs";
import { acsScripts, callSpecial, PCD, SCRIPT, SCRIPTF } from "../src/acs.mjs";
import { SPECIAL } from "../src/doomnums.mjs";
import { runScenarioIfMain, compareNetplay } from "../src/template.mjs";
import * as cap from "../src/capture.mjs";
import { addPlayerStarts, actorRows, who, result } from "../src/netacs.mjs";
import { SNAP_SERVER_CVARS, LEGACY_SERVER_CVARS } from "../src/netplay.mjs";

export const STEPPER = "ZxUvStepper", STEPPER_ED = 20481, STEPPER_TID = 27;
// [Kaori-Chani] The named scripts its frames start, and the line each logs before the number.
export const SERVER_READ = "ZxUvServer", CLIENT_READ = "ZxUvClient";
export const LOG = { [SERVER_READ]: "zxuservar server ", [CLIENT_READ]: "zxuservar client " };
// [Kaori-Chani] The lead-in frame, the steps after it, what each adds, and the tics each stands.
export const LEAD_TICS = 35, STEPS = 4, STEP = 3, STEP_GAP = 10;
// [Kaori-Chani] The server's tics from the puke to the judging: the wake, the frames and a margin.
export const JUDGE_TICS = 35 + LEAD_TICS + STEPS * STEP_GAP + 35;
// [Kaori-Chani] The values the server's steps log, the variable's default 0 plus each step.
export const STEPPED = Array.from({ length: STEPS }, (_, i) => STEP * (i + 1));
export const ROOM = [1024, 1024], STEPPER_SPOT = [256, 512];

// [Kaori-Chani] Each step sets the variable and logs it on the server, then on a client, whose
// mirror runs only the CLIENTSIDE frame, so it logs what props told it.
const stepFrames = `    TROO A 0 A_SetUserVar("user_n", user_n + ${STEP})
    TROO A 0 ACS_NamedExecute("${SERVER_READ}", 0, user_n)
    TROO A ${STEP_GAP} A_ClientsideACSExecute("${CLIENT_READ}", user_n)
`;

// [Kaori-Chani] The stepper wakes on a puke and holds after its steps, never chasing.
export const DECORATE = `
Actor ${STEPPER} ${STEPPER_ED}
{
  Monster
  Radius 16
  Height 56
  Health 1000
  +LOOKALLAROUND
  var int user_n;
  States
  {
  Spawn:
    TROO A 2 A_Look
    Loop
  See:
    TROO A ${LEAD_TICS}
${stepFrames.repeat(STEPS)}    TROO A -1
    Stop
  }
}
`;

export const STRINGS = [LOG[SERVER_READ], LOG[CLIENT_READ]];

// [Kaori-Chani] The line, then the script's first argument, the variable its frame passed.
const argLog = (i) => [PCD.BEGINPRINT, PCD.PUSHNUMBER, i, PCD.PRINTSTRING, PCD.PUSHSCRIPTVAR, 0,
  PCD.PRINTNUMBER, PCD.ENDLOG, PCD.TERMINATE];

// [Kaori-Chani] Script 1, puked on the server, wakes the stepper.
export const SCRIPTS = [
  { number: 1, type: SCRIPT.CLOSED,
    code: [...callSpecial(SPECIAL.Thing_Activate, [STEPPER_TID]), PCD.TERMINATE] },
  { name: SERVER_READ, type: SCRIPT.CLOSED, args: 1, code: argLog(0) },
  { name: CLIENT_READ, type: SCRIPT.CLOSED, flags: SCRIPTF.CLIENTSIDE, args: 1, code: argLog(1) },
];

export function buildUserVarMap() {
  const m = new UdmfMap();
  m.room(0, 0, ROOM[0], ROOM[1], { heightfloor: 0, heightceiling: 256, texturefloor: "FLOOR4_8",
    textureceiling: "CEIL3_5", lightlevel: 192 }, () => ({ side: { texturemiddle: "STARTAN2" } }));
  m.thing({ x: 640, y: 512, angle: 180, type: 1 });
  addPlayerStarts(m, [[640, 384], [640, 640], [768, 512]]);
  m.thing({ x: STEPPER_SPOT[0], y: STEPPER_SPOT[1], angle: 0, type: STEPPER_ED, id: STEPPER_TID,
    dormant: true });
  return m;
}

export function buildUserVarPk3() {
  const behavior = acsScripts(SCRIPTS, STRINGS);
  return pk3([
    { name: "maps/MAP01.wad", data: wad(mapLumps("MAP01", buildUserVarMap(), { behavior })) },
    { name: "decorate.txt", data: DECORATE },
  ]);
}

// [Kaori-Chani] The values a machine's console logged for each script, in order.
export function readsOf(text) {
  const of = (line) => [...String(text || "").matchAll(new RegExp(`${line}(-?\\d+)`, "g"))]
    .map((m) => Number(m[1]));
  return { server: of(LOG[SERVER_READ]), client: of(LOG[CLIENT_READ]) };
}

// [Kaori-Chani] A machine's reads for the PASS and FAIL lines alike.
export const readsText = (list) => (list.length ? list.join("/") : "none");

// [Kaori-Chani] The server's faults: no stepper listed, its steps not the ones stepped, or a
// CLIENTSIDE read, which only a client makes.
export function serverFaults(reads, listed) {
  const faults = [];
  if (!listed) faults.push(`it lists no ${STEPPER}, so nothing was stepped`);
  if (readsText(reads.server) !== readsText(STEPPED))
    faults.push(`it logged ${readsText(reads.server)}, not ${readsText(STEPPED)}`);
  if (reads.client.length)
    faults.push(`it ran ${CLIENT_READ} ${reads.client.length} times, which only a client runs`);
  return faults;
}

// [Kaori-Chani] A client's faults: the server's script run, a CLIENTSIDE read not once a step,
// and where `judged`, values other than the server's.
export function clientFaults(reads, server, judged) {
  const faults = [];
  if (reads.server.length) faults.push(`it ran the server's ${SERVER_READ}`);
  if (reads.client.length !== STEPS)
    faults.push(`it read the mirror's variable ${reads.client.length} times, not once for each `
      + `of ${STEPS} steps`);
  else if (judged && readsText(reads.client) !== readsText(server))
    faults.push(`it read the mirror's variable as ${readsText(reads.client)}, not `
      + `${readsText(server)} as the server did`);
  return faults;
}

// [Kaori-Chani] Whether a config's client reads are judged: at level 3 with the snapshot on, which
// --matrix's level over the legacy config is not.
export const isJudged = (config) => Number(config?.serverCvars?.fua_snap_nolegacy ?? 0) >= 3
  && Number(config?.serverCvars?.fua_snap ?? 1) !== 0;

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
  const listed = (await actorRows(sc, { all: true })).some((a) => a.c === STEPPER);
  // [Kaori-Chani] Legacy's copy runs its frames its own way, so its reads are recorded only.
  const judged = isJudged(ctx?.config);
  const faults = serverFaults(server, listed).map((f) => `${who(set.server)}: ${f}`);
  const named = [];
  for (const m of set.clients) {
    faults.push(...clientFaults(reads.get(m), server.server, judged).map((f) => `${who(m)}: ${f}`));
    named.push(`${who(m)} ${readsText(reads.get(m).client)}`);
  }
  const r = result(label, faults, `the server steps its user variable ${readsText(STEPPED)}`
    + (judged ? ", and each client reads the same off the mirror" : ""));
  return { ...r, line: `${r.line}; variable reads: the server ${readsText(server.server)}; `
    + `${named.join("; ")}` };
}

// [Kaori-Chani] Legacy as the control, whose reads are recorded, then level 3, which is judged.
export const CONFIGS = [
  { name: "legacy", players: 1, observers: 1, serverCvars: LEGACY_SERVER_CVARS },
  { name: "snap3", players: 1, observers: 1,
    serverCvars: { ...SNAP_SERVER_CVARS, fua_snap_nolegacy: 3 } },
];

runScenarioIfMain(import.meta.url, () => ({ name: "netmirroruservar", wad: buildUserVarPk3(),
  maps: ["MAP01"], configs: CONFIGS, judgeNetplay }), compareNetplay);
