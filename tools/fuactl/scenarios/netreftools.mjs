// [Doruk-Aksoy] The refs' tools online (features/actor-refs, features/acs-queries): exit 0 when a server's fua_SetPointer gives a zombie the player as its master and
// every client, a late joiner too, sees it friendly; when a client's own fua_SetPointer and actor data work on its copies, FQ_DATA finding each copy once
// and never the server's data but a key FUASYNC names; and when the server's FQ_DATA finds what its own scripts set.
//
// usage:  node scenarios/netreftools.mjs
import { UdmfMap, wad, mapLumps, pk3 } from "../src/udmf.mjs";
import { acsScripts, callFunc, ACSF, PCD, SCRIPT, SCRIPTF } from "../src/acs.mjs";
import { SPECIAL, THING } from "../src/doomnums.mjs";
import { runScenarioIfMain, compareNetplay } from "../src/template.mjs";
import { addClient } from "../src/netplay.mjs";
import { onSnapshots } from "../src/netacs.mjs";
import * as cap from "../src/capture.mjs";
import { FN, FQ, AAPTR } from "./reftools.mjs";

export const TID = { zombie: 5, barrel: 7 };
// [Doruk-Aksoy] The clients' answers, then the server's.
export const CLIENT_CVARS = ["zx_friend", "zx_tracer", "zx_own", "zx_theirs", "zx_synced"];
export const SERVER_CVARS = ["zx_sset", "zx_sfound"];
export const STRINGS = [...CLIENT_CVARS, ...SERVER_CVARS, "FRIENDLY", "server", "client", "synced"];
const S = Object.fromEntries(STRINGS.map((s, i) => [s, i]));
const AAPTR_PLAYER1 = 0x40;
export const SET_SCRIPT = 1, SEND_SCRIPT = 2, CLIENT_SCRIPT = 3;
const FX = (n) => n * 65536;
const ROOM = { heightfloor: 0, heightceiling: 256, texturefloor: "FLOOR4_8", textureceiling: "CEIL3_5", lightlevel: 192 };

const fn = (name, ...args) => callFunc(FN[name], args);
const run = (...calls) => calls.flatMap((c) => [...c, PCD.DROP]);
const handle = (tid) => fn("GetActorHandle", tid);
const userCvar = (cvar, words) => [...callFunc(ACSF.ConsolePlayerNumber, []), PCD.PUSHNUMBER, S[cvar], ...words, PCD.CALLFUNC, 3, ACSF.SetUserCVar, PCD.DROP];
const serverCvar = (cvar, words) => run(callFunc(ACSF.SetCVar, [S[cvar], words]));
// [Doruk-Aksoy] How many actors in the room have `key` at `value`, by a query of the script's own.
const found = (key, value) => [...fn("QueryCreate"), PCD.ASSIGNGLOBALVAR, 0, ...run(fn("QueryFilter", [PCD.PUSHGLOBALVAR, 0], FQ.DATA, S[key], value)),
  ...fn("FindActors", [PCD.PUSHGLOBALVAR, 0], FX(256), FX(256), 0, FX(2048))];

export const SCRIPTS = {
  // [Doruk-Aksoy] On the server: the player's body as the zombie's master, a value on the barrel only the server has, and one FUASYNC sends.
  [SET_SCRIPT]: [...serverCvar("zx_sset", fn("SetPointer", TID.zombie, AAPTR.MASTER, fn("GetActorHandle", 0, AAPTR_PLAYER1))),
    ...run(fn("SetActorData", handle(TID.barrel), S.server, 3)), ...run(fn("SetActorData", handle(TID.barrel), S.synced, 4)), ...serverCvar("zx_sfound", found("server", 3)), PCD.TERMINATE],
  [SEND_SCRIPT]: [PCD.PUSHNUMBER, CLIENT_SCRIPT, PCD.PUSHNUMBER, 0, PCD.LSPEC1 + 1, SPECIAL.ACS_ExecuteAlways, PCD.TERMINATE],
  // [Doruk-Aksoy] On each client: the zombie's side, a tracer set here on this client's copies, and its own data found once, with the server's synced key and none of its others.
  [CLIENT_SCRIPT]: [...userCvar("zx_friend", callFunc(ACSF.CheckFlag, [TID.zombie, S.FRIENDLY])),
    ...userCvar("zx_tracer", [...run(fn("SetPointer", handle(TID.barrel), AAPTR.TRACER, handle(TID.zombie))),
      ...fn("HandlePointer", handle(TID.barrel), AAPTR.TRACER), ...handle(TID.zombie), PCD.EQ]),
    ...run(fn("SetActorData", handle(TID.barrel), S.client, 5)), ...userCvar("zx_own", found("client", 5)), ...userCvar("zx_theirs", found("server", 3)), ...userCvar("zx_synced", found("synced", 4)), PCD.TERMINATE],
};

export function buildNetRefToolsPk3() {
  const m = new UdmfMap();
  m.room(0, 0, 512, 512, ROOM, () => ({ side: { texturemiddle: "STARTAN2" } }));
  for (const [type, x] of [[1, 128], [2, 256], [3, 384]]) m.thing({ x, y: 64, angle: 270, type });
  m.thing({ x: 100, y: 400, angle: 90, type: THING.Zombieman, id: TID.zombie, ambush: true });
  m.thing({ x: 300, y: 300, angle: 0, type: THING.ExplosiveBarrel, id: TID.barrel });
  const scripts = Object.entries(SCRIPTS).map(([number, code]) => ({ code, number: Number(number), type: SCRIPT.CLOSED, ...(Number(number) === CLIENT_SCRIPT ? { flags: SCRIPTF.CLIENTSIDE } : {}) }));
  return pk3([
    { name: "maps/MAP01.wad", data: wad(mapLumps("MAP01", m, { behavior: acsScripts(scripts, STRINGS, { enhanced: true }) })) },
    { name: "fuasync.txt", data: "Class ExplosiveBarrel { Synced }\n" },
    { name: "cvarinfo.txt", data: [...CLIENT_CVARS.map((s) => `user int ${s} = -7;\n`), ...SERVER_CVARS.map((s) => `server int ${s} = -7;\n`)].join("") },
  ]);
}

export const WANT = { zx_friend: 1, zx_tracer: 1, zx_own: 1, zx_theirs: 0, zx_synced: 1 };
export const WANT_SERVER = { zx_sset: 1, zx_sfound: 1 };

// [Doruk-Aksoy] What is wrong with one machine's cvars against `want`.
export const judgeReads = (who, got, want) => Object.keys(want).filter((k) => got[k] !== want[k]).map((k) => `${who} read ${k} ${got[k]}, not ${want[k]}`);

// [Doruk-Aksoy] One machine's cvars, read one at a time, as each is a console line of its own.
async function readCvars(c, exec, want) {
  const got = {};
  for (const k of Object.keys(want)) got[k] = Number(/is "(-?\d+)"/.exec(String(await exec(c, k)))?.[1]);
  return got;
}

export async function judgeNetplay(set, label, _opts = {}, deps = {}) {
  const { exec = cap.exec, waitTics = cap.waitTics, join = addClient } = deps;
  const sc = set.server.c;
  const [player] = set.clients;
  await waitTics(sc, 35);
  await exec(sc, `puke ${SET_SCRIPT}`);
  const late = await join(set, { role: "latejoin" });
  await waitTics(sc, 35);
  await exec(sc, `puke ${SEND_SCRIPT}`);
  await waitTics(sc, 35);
  const faults = judgeReads("the server", await readCvars(sc, exec, WANT_SERVER), WANT_SERVER);
  faults.push(...judgeReads("the player's client", await readCvars(player.c, exec, WANT), WANT));
  faults.push(...judgeReads("the late joiner", await readCvars(late.c, exec, WANT), WANT));
  return { line: faults.length ? `FAIL ${label}: ${faults.join("; ")}` : `PASS ${label}: each client, a late joiner too, saw the zombie on its new master's side, set its own copies' pointers and found its own data and the server's synced key once, and none of the server's other data`, failed: faults.length ? 1 : 0 };
}

export const CONFIGS = onSnapshots([{ name: "snap3", players: 1, serverCvars: { fua_snap_nolegacy: 3, sv_nomonsters: 0 } }]);

runScenarioIfMain(import.meta.url, () => ({ name: "netreftools", wad: buildNetRefToolsPk3(), maps: ["MAP01"], configs: CONFIGS, judgeNetplay }), compareNetplay);
