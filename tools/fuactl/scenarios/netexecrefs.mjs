// [Doruk-Aksoy] Part 4, refs across machines (features/actor-refs): exit 0 when fua_NamedExecuteRefs gives each client, a late joiner too, its own ref for a server ref,
// which fua_RefNetID maps back to the server's net ref and fua_NetIDRef finds, 0 for a server-only actor and once the actor is gone, a plain argument unchanged,
// and when a player respawns a ref to the old body names the corpse or 0 on every machine, never the new body, the body count agreeing on a late joiner;
// a call with no activator waits for a new actor, one whose ref never arrives runs at the wait's end with its activator and 0, with no activator too,
// a late joiner sent an old actor at once takes it, as does a slow one while its fill is unacked, and a spectator watching the player takes the player's body;
// a routed effect sent in its spawn tic, with its fua_RefNetID, reaches every client, and a still player's index names its body on its own client and on a spectator watching it.
//
// usage:  node scenarios/netexecrefs.mjs
import { UdmfMap, wad, mapLumps, pk3 } from "../src/udmf.mjs";
import { acsScripts, callFunc, ACSF, PCD, SCRIPT, SCRIPTF } from "../src/acs.mjs";
import { SPECIAL } from "../src/doomnums.mjs";
import { runScenarioIfMain, compareNetplay } from "../src/template.mjs";
import { addClient } from "../src/netplay.mjs";
import { onSnapshots } from "../src/netacs.mjs";
import * as cap from "../src/capture.mjs";

export const MARK = "ZxRefMark";
export const SERVER_ONLY = "ZxRefServer";
export const COS = "ZxRefCos";
export const PLAYER_CLASS = "DoomPlayer";
// [Doruk-Aksoy] The index the server gives the player's body.
export const BODY_INDEX = 12;
export const NEWREF = -2147483648;
export const FN = { NamedExecuteRefs: 24157, RefNetID: 24158, NetIDRef: 24159, SetActivator: 12, SetActorIndex: 24154, ActorByIndex: 24156 };
const AAPTR_PLAYER1 = 0x40;
const P = { NE: 20, MULTIPLY: 16, ANDBITWISE: 72 };
// [Doruk-Aksoy] The client cvars each script writes, then the server's own cvars.
export const CLIENT_CVARS = ["zx_e1", "zx_e2", "zx_e3", "zx_e4", "zx_e5", "zx_e6", "zx_b1", "zx_a1", "zx_d1", "zx_d2", "zx_k1", "zx_s1", "zx_s2", "zx_x1", "zx_x2", "zx_y1", "zx_y2", "zx_f1", "zx_r1", "zx_r2", "zx_w1"];
export const SERVER_CVARS = ["zx_v1", "zx_v3", "zx_v4"];
export const STRINGS = ["zx_take", "zx_body", "zx_corpse", "zx_stale", "zx_expire", "zx_expirenone", "zx_fresh", "zx_routed", "zx_watched", MARK, SERVER_ONLY, COS, PLAYER_CLASS, ...CLIENT_CVARS, ...SERVER_CVARS];
const S = Object.fromEntries(STRINGS.map((s, i) => [s, i]));
export const SCRIPTS = { setup: 1, send: 2, body: 3, after: 4, remove: 5, stale: 6, expire: 7, expirenone: 8, fresh: 9, routed: 10, indexbody: 11, watched: 12 };
// [Doruk-Aksoy] fua_NamedExecuteRefs's masks: take's args 1, 2 and 4 (the fourth no ref, so it goes as it is), the body's arg 1, stale's args 1 and 2.
export const MASK = { take: 0b1011, body: 0b0001, stale: 0b0011 };
export const PLAIN = 42;
// [Doruk-Aksoy] A ping under SNAPCL_MAX_PENDING's 64 frames (1.8 s), so the fill a joiner is sent at its connection stays unacked for most of a second after it is in the level.
export const SLOW_PING = 1500;
const fixed = (v) => Math.round(v * 65536);
const ROOM = { heightfloor: 0, heightceiling: 256, texturefloor: "FLOOR4_8", textureceiling: "CEIL3_5", lightlevel: 192 };

export const DECORATE = `actor ${MARK}\n{\n  Radius 8\n  Height 16\n  States\n  {\n  Spawn:\n    BAR1 A -1\n    Stop\n  }\n}\n`
  + `actor ${SERVER_ONLY} : ${MARK}\n{\n  +SERVERSIDEONLY\n}\n`
  // [Doruk-Aksoy] +NONETID with no actions, as netcosref's, so the cosmetic route holds it with no NetID until its flush.
  + `actor ${COS}\n{\n  +NONETID\n  +NOINTERACTION\n  +NOGRAVITY\n  States\n  {\n  Spawn:\n    BAL1 A -1\n    Stop\n  }\n}\n`;

const g = (n) => [PCD.PUSHGLOBALVAR, n];
const arg = (n) => [PCD.PUSHSCRIPTVAR, n];
const ref = () => callFunc(ACSF.fua_ActivatorRef, []);
const drop = (words) => [...words, PCD.DROP];
const setGlobal = (n, words) => [...words, PCD.ASSIGNGLOBALVAR, n];
const execRefs = (script, mask, a) => drop(callFunc(FN.NamedExecuteRefs, [S[script], mask, ...a]));
const toBody = () => drop(callFunc(FN.SetActivator, [0, AAPTR_PLAYER1]));
// [Doruk-Aksoy] A mark made now by FUA_NEWREF into global n, sent in the first argument and, unless kept, removed in the same tic, so its enter never goes out.
const sendNew = (n, script, keep) => [...setGlobal(n, callFunc(ACSF.SpawnForced, [S[MARK], fixed(512), fixed(384), 0, NEWREF, 0])),
  ...execRefs(script, 0b0001, [g(n), 0, 0, 0]), ...(keep ? [] : [...g(n), PCD.LSPEC1, SPECIAL.Thing_Remove])];
// [Doruk-Aksoy] 0 for no actor, 1 for a ref (at or below FUA_REF_MAX), 2 for anything else.
const refKind = (words) => [...words, PCD.PUSHNUMBER, 0, P.NE, PCD.PUSHNUMBER, 1, ...words, PCD.PUSHNUMBER, -1073741824, PCD.GT, PCD.ADD, P.MULTIPLY];
const userCvar = (cvar, words) => [...callFunc(ACSF.ConsolePlayerNumber, []), PCD.PUSHNUMBER, S[cvar], ...words, PCD.CALLFUNC, 3, ACSF.SetUserCVar, PCD.DROP];
const serverCvar = (cvar, words) => drop(callFunc(ACSF.SetCVar, [S[cvar], words]));
// [Doruk-Aksoy] 0 for no actor, 1 for an actor other than the activator, 3 for the activator itself: what a ref to a player's old body may be.
const notActivator = (words) => [...words, PCD.PUSHNUMBER, 0, P.NE, ...words, PCD.PUSHNUMBER, 0, P.NE, ...words, ...ref(), PCD.EQ, PCD.ANDLOGICAL, PCD.PUSHNUMBER, 2, P.MULTIPLY, PCD.ADD];

// [Doruk-Aksoy] The server's scripts, puked in turn: a synced mark and a server-only one spawned by FUA_NEWREF, the mark's net ref kept in global 2.
export const SERVER = {
  setup: [...setGlobal(0, callFunc(ACSF.SpawnForced, [S[MARK], fixed(640), fixed(256), 0, NEWREF, 0])),
    ...setGlobal(1, callFunc(ACSF.SpawnForced, [S[SERVER_ONLY], fixed(704), fixed(256), 0, NEWREF, 0])),
    ...setGlobal(2, callFunc(FN.RefNetID, [g(0)])), PCD.TERMINATE],
  send: [...execRefs("zx_take", MASK.take, [g(0), g(1), g(2), PLAIN]), PCD.TERMINATE],
  // [Doruk-Aksoy] The player's body as the activator, its ref and net ref kept in globals 3 and 4 and sent.
  body: [...toBody(), ...setGlobal(3, ref()), ...setGlobal(4, callFunc(FN.RefNetID, [g(3)])), ...execRefs("zx_body", MASK.body, [g(3), g(4), 0, 0]), PCD.TERMINATE],
  // [Doruk-Aksoy] After a respawn: the old net ref finds nothing, the old ref names an actor that is not the new body, and both go to the clients.
  after: [...serverCvar("zx_v3", callFunc(FN.NetIDRef, [g(4)])), ...toBody(),
    ...serverCvar("zx_v4", [...g(3), PCD.PUSHNUMBER, 0, P.NE, ...g(3), ...ref(), P.NE, PCD.ANDLOGICAL]),
    ...execRefs("zx_corpse", MASK.body, [g(3), g(4), 0, 0]), PCD.TERMINATE],
  remove: [...g(0), PCD.LSPEC1, SPECIAL.Thing_Remove, PCD.TERMINATE],
  stale: [...serverCvar("zx_v1", callFunc(FN.NetIDRef, [g(2)])), ...execRefs("zx_stale", MASK.stale, [g(0), g(2), 0, 0]), PCD.TERMINATE],
  // [Doruk-Aksoy] A ref that never arrives, with the player's body as the activator, then with none (the console's puke), and a new one that does, with none.
  expire: [...toBody(), ...sendNew(5, "zx_expire", false), PCD.TERMINATE],
  expirenone: [...sendNew(6, "zx_expirenone", false), PCD.TERMINATE],
  fresh: [...sendNew(7, "zx_fresh", true), PCD.TERMINATE],
  // [Doruk-Aksoy] A routed effect sent in its spawn tic, before its flush, with its net ref taken in the same tic.
  routed: [...setGlobal(8, callFunc(ACSF.SpawnForced, [S[COS], fixed(576), fixed(384), fixed(32), NEWREF, 0])),
    ...setGlobal(9, callFunc(FN.RefNetID, [g(8)])), ...execRefs("zx_routed", 0b0001, [g(8), g(9), 0, 0]), PCD.TERMINATE],
  indexbody: [...toBody(), ...drop(callFunc(FN.SetActorIndex, [0, BODY_INDEX])), PCD.TERMINATE],
  watched: [...toBody(), ...execRefs("zx_watched", 0, [0, 0, 0, 0]), PCD.TERMINATE],
};

// [Doruk-Aksoy] The clientside scripts the server starts, each writing this client's user cvars.
export const CLIENT = {
  zx_take: [...userCvar("zx_e1", [...callFunc(FN.RefNetID, [arg(0)]), ...arg(2), PCD.EQ]),
    ...userCvar("zx_e2", arg(1)),
    ...userCvar("zx_e3", callFunc(ACSF.CheckActorClass, [arg(0), S[MARK]])),
    ...userCvar("zx_e4", arg(3)),
    ...userCvar("zx_e5", callFunc(ACSF.CheckActorClass, [callFunc(FN.NetIDRef, [arg(2)]), S[MARK]])),
    ...userCvar("zx_e6", callFunc(ACSF.CheckActorClass, [callFunc(FN.NetIDRef, [[...arg(2), PCD.PUSHNUMBER, 0xFFFF, P.ANDBITWISE]]), S[MARK]])),
    PCD.TERMINATE],
  // [Doruk-Aksoy] The body's ref is kept in map variable 0, which the corpse script reads after the respawn; a1 is ActivatorRef naming that body, a remote player's on the late joiner.
  zx_body: [...userCvar("zx_b1", [...callFunc(FN.RefNetID, [arg(0)]), ...arg(1), PCD.EQ]),
    ...userCvar("zx_a1", [...callFunc(FN.RefNetID, [ref()]), ...arg(1), PCD.EQ]), ...arg(0), PCD.ASSIGNMAPVAR, 0, PCD.TERMINATE],
  zx_corpse: [...userCvar("zx_d1", notActivator(arg(0))), ...userCvar("zx_d2", callFunc(FN.NetIDRef, [arg(1)])),
    ...userCvar("zx_k1", notActivator([PCD.PUSHMAPVAR, 0])), PCD.TERMINATE],
  zx_stale: [...userCvar("zx_s1", arg(0)), ...userCvar("zx_s2", callFunc(FN.NetIDRef, [arg(1)])), PCD.TERMINATE],
  zx_expire: [...userCvar("zx_x1", refKind(arg(0))), ...userCvar("zx_x2", [...ref(), PCD.PUSHNUMBER, 0, P.NE]), PCD.TERMINATE],
  zx_expirenone: [...userCvar("zx_y1", refKind(arg(0))), ...userCvar("zx_y2", [...ref(), PCD.PUSHNUMBER, 0, PCD.EQ]), PCD.TERMINATE],
  zx_fresh: [...userCvar("zx_f1", callFunc(ACSF.CheckActorClass, [arg(0), S[MARK]])), PCD.TERMINATE],
  zx_routed: [...userCvar("zx_r1", callFunc(ACSF.CheckActorClass, [arg(0), S[COS]])),
    ...userCvar("zx_r2", callFunc(ACSF.CheckActorClass, [callFunc(FN.NetIDRef, [arg(1)]), S[COS]])), PCD.TERMINATE],
  // [Doruk-Aksoy] 1 when the body's index names a player and that player is the activator, the body the server sent.
  zx_watched: [...userCvar("zx_w1", [...callFunc(ACSF.CheckActorClass, [callFunc(FN.ActorByIndex, [BODY_INDEX]), S[PLAYER_CLASS]]),
    ...callFunc(FN.ActorByIndex, [BODY_INDEX]), ...ref(), PCD.EQ, PCD.ANDLOGICAL]), PCD.TERMINATE],
};

export function buildNetExecRefsPk3() {
  const m = new UdmfMap();
  m.room(0, 0, 1024, 512, ROOM, () => ({ side: { texturemiddle: "STARTAN2" } }));
  for (const [type, x] of [[1, 128], [2, 256], [3, 384]]) m.thing({ x, y: 64, angle: 90, type });
  const scripts = [...Object.entries(SCRIPTS).map(([k, number]) => ({ code: SERVER[k], number, type: SCRIPT.CLOSED })),
    ...Object.entries(CLIENT).map(([name, code]) => ({ code, name, args: 4, type: SCRIPT.CLOSED, flags: SCRIPTF.CLIENTSIDE }))];
  return pk3([
    { name: "maps/MAP01.wad", data: wad(mapLumps("MAP01", m, { behavior: acsScripts(scripts, STRINGS, { enhanced: true }) })) },
    { name: "DECORATE", data: DECORATE },
    { name: "cvarinfo.txt", data: [...CLIENT_CVARS.map((s) => `user int ${s} = -7;\n`), ...SERVER_CVARS.map((s) => `server int ${s} = -7;\n`)].join("") },
  ]);
}

// [Doruk-Aksoy] What each read should be; a ref to the old body may name the corpse (1) or nothing (0), never the activator's new body (3).
export const WANT = {
  take: { e1: 1, e2: 0, e3: 1, e4: PLAIN, e5: 1, e6: 1 },
  body: { b1: 1, a1: 1 },
  corpse: { d1: [0, 1], d2: [0], k1: [0, 1] },
  stale: { s1: 0, s2: 0 },
  server: { v3: 0, v4: 1 },
  serverStale: { v1: 0 },
  expire: { x1: 0, x2: 1 },
  expireNone: { y1: 0, y2: 1 },
  // [Doruk-Aksoy] Below level 3 the legacy spawn reaches the client before the script and its removal after, so the ref may name it then.
  expireLegacy: { x1: [0, 1], x2: 1 },
  expireNoneLegacy: { y1: [0, 1], y2: 1 },
  fresh: { f1: 1 },
  routed: { r1: 1, r2: 1 },
  // [Doruk-Aksoy] Below level 3 a client never waits for a ref, and a routed effect reaches it only by snapshot, after the script, so it may read 0 (the user's call, 2026-12-24).
  routedLegacy: { r1: [0, 1], r2: [0, 1] },
  watched: { w1: 1 },
};

// [Doruk-Aksoy] What is wrong with `got` against `want`, whose value is one number or the list of those allowed.
export function judgeReads(who, got, want) {
  const faults = [];
  for (const [k, w] of Object.entries(want)) {
    const ok = Array.isArray(w) ? w.includes(got[k]) : got[k] === w;
    if (!ok) faults.push(`${who} read ${k} ${got[k]}, not ${Array.isArray(w) ? w.join(" or ") : w}`);
  }
  return faults;
}

// [Doruk-Aksoy] The cvars `want` names, read one console line each.
async function readCvars(c, exec, want) {
  const got = {};
  for (const k of Object.keys(want)) got[k] = Number(/is "(-?\d+)"/.exec(String(await exec(c, `zx_${k}`)))?.[1]);
  return got;
}

export async function judgeNetplay(set, label, _opts = {}, deps = {}) {
  const { exec = cap.exec, waitTics = cap.waitTics, join = addClient, waitInLevel = cap.waitInLevel } = deps;
  const sc = set.server.c;
  const [player] = set.clients;
  const puke = async (name, tics = 35) => { await exec(sc, `puke ${SCRIPTS[name]}`); await waitTics(sc, tics); };
  const faults = [];
  const check = async (who, c, want) => faults.push(...judgeReads(who, await readCvars(c, exec, want), want));
  await waitTics(sc, 35);
  await puke("setup", 10);
  await puke("send");
  await check("the player's client", player.c, WANT.take);
  await puke("body");
  await check("the player's client", player.c, WANT.body);
  // [Doruk-Aksoy] The player dies and respawns, so the reserved net id names a new body.
  await exec(player.c, "kill");
  await waitTics(sc, 40);
  await exec(player.c, "+use");
  await waitTics(sc, 5);
  await exec(player.c, "-use");
  await waitTics(sc, 35);
  await puke("after");
  await check("the server", sc, WANT.server);
  await check("the player's client after the respawn", player.c, WANT.corpse);
  // [Doruk-Aksoy] The early call's wait is 35 tics and 35 frames, so each read waits past it.
  await puke("fresh");
  await check("the player's client given a new actor with no activator", player.c, WANT.fresh);
  const level = Number(/is "(\d+)"/.exec(String(await exec(sc, "fua_snap_nolegacy")))?.[1] ?? 3);
  await puke("routed");
  await check("the player's client given a routed effect in its spawn tic", player.c, level >= 3 ? WANT.routed : WANT.routedLegacy);
  await puke("indexbody", 10);
  await puke("watched");
  await check("the player's client reading its own body's index", player.c, WANT.watched);
  await puke("expire", 70);
  await check("the player's client given a ref that never arrives", player.c, level >= 3 ? WANT.expire : WANT.expireLegacy);
  await puke("expirenone", 70);
  await check("the player's client given a ref that never arrives, with no activator", player.c, level >= 3 ? WANT.expireNone : WANT.expireNoneLegacy);
  // [Doruk-Aksoy] Sent at once, the old mark's enter may still be in the joiner's unacked frames.
  const late = await join(set, { role: "latejoin" });
  await puke("send");
  await check("the late joiner at once", late.c, WANT.take);
  await waitTics(sc, 35);
  await puke("send");
  await puke("body");
  await check("the late joiner", late.c, { ...WANT.take, ...WANT.body });
  await check("the player's client on the new body", player.c, WANT.body);
  // [Doruk-Aksoy] Sent the moment the slow joiner is in the level, while its fill's enters are unacked, so only EnterInFlight lets the old mark through.
  const sendOnArrival = { waitInLevel: async (c, ms) => { await waitInLevel(c, ms); await exec(sc, `puke ${SCRIPTS.send}`); } };
  const slow = await join(set, { role: "slow", lag: SLOW_PING }, sendOnArrival);
  await waitTics(sc, 105);
  await check("a slow joiner sent an old actor while its fill is unacked", slow.c, WANT.take);
  await puke("remove");
  await puke("stale");
  await check("the server once the mark is gone", sc, WANT.serverStale);
  await check("the player's client once the mark is gone", player.c, WANT.stale);
  await check("the late joiner once the mark is gone", late.c, WANT.stale);
  // [Doruk-Aksoy] A spectator watching the player is sent the player's body, as players are never checked.
  const watcher = await join(set, { role: "spectator" });
  await exec(watcher.c, "spectate");
  await waitTics(sc, 35);
  await exec(watcher.c, "spynext");
  await waitTics(sc, 5);
  await puke("body");
  await check("a spectator watching the player", watcher.c, WANT.body);
  // [Doruk-Aksoy] The watched player stands still, so no record of it follows the spynext that drops its mirror.
  await puke("watched");
  await check("a spectator watching a still, indexed player", watcher.c, WANT.watched);
  return { line: faults.length ? `FAIL ${label}: ${faults.join("; ")}` : `PASS ${label}: each client, a late joiner too, took its own ref for the server's, 0 for a server-only actor and a gone one, ActivatorRef named the same body, a remote player's too, a ref to a respawned player's old body named the corpse or nothing, never the new body, a call with no activator waited for a new actor, one whose ref never arrived ran with its activator and 0, with none too, a late joiner sent an old actor at once took it, as did a slow one while its fill was unacked, a spectator watching the player took the body, a routed effect sent in its spawn tic arrived, and a still player's index named its body on its own client and a watcher`, failed: faults.length ? 1 : 0 };
}

export const CONFIGS = onSnapshots([{ name: "snap3", players: 1, serverCvars: { fua_snap_nolegacy: 3 } },
  { name: "snap3threaded", players: 1, serverCvars: { fua_snap_nolegacy: 3 }, clientCvars: { fua_client_gamethread: 1 } }, { name: "snap2", players: 1 }]);

runScenarioIfMain(import.meta.url, () => ({ name: "netexecrefs", wad: buildNetExecRefsPk3(), maps: ["MAP01"], configs: CONFIGS, judgeNetplay }), compareNetplay);
