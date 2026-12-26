// [Doruk-Aksoy] N-2 to N-4, the actor index online (features/actor-refs, features/net-snapshot): exit 0 when the indices a server script gives two barrels,
// one in the index group's narrow form and one in its wide form, and a routed cosmetic copy it indexed before its flush, reach every client, a late joiner
// too, so each client's fua_ActorIndex and fua_ActorByIndex answer as the server's do, follow the server when it moves an index, and refuse a client's own set;
// each player's body holds one index on every client, its own or another's, so ActorIndex of the body fua_ActorByIndex finds is the index asked for;
// a ClientSetup script reads its own mirror's index on each client, on a late joiner and on a mirror made again (#790).
//
// usage:  node scenarios/netactorindex.mjs
import { UdmfMap, wad, mapLumps, pk3 } from "../src/udmf.mjs";
import { acsScripts, callFunc, ACSF, PCD, SCRIPT, SCRIPTF } from "../src/acs.mjs";
import { SPECIAL, THING } from "../src/doomnums.mjs";
import { runScenarioIfMain, compareNetplay } from "../src/template.mjs";
import { addClient } from "../src/netplay.mjs";
import { onSnapshots } from "../src/netacs.mjs";
import * as cap from "../src/capture.mjs";

export const FX_CLASS = "ZxIdxFx", SETUP_CLASS = "ZxIdxSetup", SETUP_SCRIPT = "ZxIdxSetupLog";
export const NEWREF = -2147483648;
export const FN = { SetActorIndex: 24154, ActorIndex: 24155, ActorByIndex: 24156 };
// [Doruk-Aksoy] Barrel A takes a narrow index, barrel B one past 16383, which the group sends wide, and the copy its own.
export const TID = { a: 5, b: 6 };
export const INDEX = { narrow: 3, wide: 20000, fx: 9, refused: 77, setup: 11, player: 101 };
export const CVARS = ["zx_ia", "zx_ib", "zx_ifx", "zx_i3", "zx_iset", "zx_isetup", "zx_ip0", "zx_ip1"];
export const STRINGS = [...CVARS, FX_CLASS, SETUP_CLASS, SETUP_SCRIPT];
// [Doruk-Aksoy] fua_csnap_remake's reply when it dropped the mirrors.
export const REMADE_RE = /mirrors dropped/;
const S = Object.fromEntries(STRINGS.map((s, i) => [s, i]));
export const SET_SCRIPT = 1, SEND_SCRIPT = 2, CLIENT_SCRIPT = 3, MOVE_SCRIPT = 4, ENTER_SCRIPT = 5;
const fixed = (v) => Math.round(v * 65536);
const ROOM = { heightfloor: 0, heightceiling: 256, texturefloor: "FLOOR4_8", textureceiling: "CEIL3_5", lightlevel: 192 };

// [Doruk-Aksoy] The setup monster's ClientSetup runs the CLIENTSIDE script that reads its own index.
export const DECORATE = `actor ${FX_CLASS}\n{\n  +NONETID\n  +NOINTERACTION\n  +NOGRAVITY\n  States\n  {\n  Spawn:\n    BAL1 A -1\n    Stop\n  }\n}\n`
  + `actor ${SETUP_CLASS}\n{\n  Monster\n  Health 100000\n  Radius 20\n  Height 56\n  States\n  {\n  Spawn:\n    POSS A -1\n    Stop\n  ClientSetup:\n    TNT1 A 0 A_ClientsideACSExecute("${SETUP_SCRIPT}")\n    Stop\n  }\n}\n`;

const setIndex = (who, n) => [...callFunc(FN.SetActorIndex, [who, n]), PCD.DROP];
const userCvar = (cvar, words) => [...callFunc(ACSF.ConsolePlayerNumber, []), PCD.PUSHNUMBER, cvar, ...words, PCD.CALLFUNC, 3, ACSF.SetUserCVar, PCD.DROP];

// [Doruk-Aksoy] On the server: both barrels indexed, then a routed copy and the setup monster spawned by FUA_NEWREF and each indexed in the same tic.
export const SET_WORDS = [...setIndex(TID.a, INDEX.narrow), ...setIndex(TID.b, INDEX.wide),
  ...callFunc(ACSF.SpawnForced, [S[FX_CLASS], fixed(640), fixed(256), fixed(32), NEWREF, 0]), PCD.ASSIGNGLOBALVAR, 0,
  ...setIndex([PCD.PUSHGLOBALVAR, 0], INDEX.fx),
  ...callFunc(ACSF.SpawnForced, [S[SETUP_CLASS], fixed(768), fixed(256), 0, NEWREF, 0]), PCD.ASSIGNGLOBALVAR, 1,
  ...setIndex([PCD.PUSHGLOBALVAR, 1], INDEX.setup), PCD.TERMINATE];
// [Doruk-Aksoy] On the server: the wide index moved to barrel A, which frees A's narrow one and takes the wide one from B.
export const MOVE_WORDS = [...setIndex(TID.a, INDEX.wide), PCD.TERMINATE];
export const SEND_WORDS = [PCD.PUSHNUMBER, CLIENT_SCRIPT, PCD.PUSHNUMBER, 0, PCD.LSPEC1 + 1, SPECIAL.ACS_ExecuteAlways, PCD.TERMINATE];
// [Doruk-Aksoy] Clientside: what this client's index answers, kept in its user cvars.
export const CLIENT_WORDS = [
  ...userCvar(S.zx_ia, callFunc(FN.ActorIndex, [TID.a])),
  ...userCvar(S.zx_ib, callFunc(FN.ActorIndex, [TID.b])),
  ...userCvar(S.zx_ifx, callFunc(ACSF.CheckActorClass, [callFunc(FN.ActorByIndex, [INDEX.fx]), S[FX_CLASS]])),
  ...userCvar(S.zx_i3, callFunc(FN.ActorByIndex, [INDEX.narrow])),
  ...userCvar(S.zx_iset, callFunc(FN.SetActorIndex, [TID.b, INDEX.refused])),
  ...[0, 1].flatMap((n) => userCvar(S[`zx_ip${n}`], callFunc(FN.ActorIndex, [callFunc(FN.ActorByIndex, [INDEX.player + n])]))),
  PCD.TERMINATE];
// [Doruk-Aksoy] On the server as each player enters: its body indexed by its player number.
export const ENTER_WORDS = [...setIndex(0, [PCD.PLAYERNUMBER, PCD.PUSHNUMBER, INDEX.player, PCD.ADD]), PCD.TERMINATE];
export const SETUP_WORDS = [...userCvar(S.zx_isetup, callFunc(FN.ActorIndex, [0])), PCD.TERMINATE];

export function buildNetIndexPk3() {
  const m = new UdmfMap();
  m.room(0, 0, 1024, 512, ROOM, () => ({ side: { texturemiddle: "STARTAN2" } }));
  for (const [type, x] of [[1, 128], [2, 256], [3, 384]]) m.thing({ x, y: 64, angle: 90, type });
  m.thing({ x: 384, y: 300, angle: 0, type: THING.ExplosiveBarrel, id: TID.a });
  m.thing({ x: 512, y: 300, angle: 0, type: THING.ExplosiveBarrel, id: TID.b });
  const scripts = [{ code: SET_WORDS, number: SET_SCRIPT, type: SCRIPT.CLOSED }, { code: SEND_WORDS, number: SEND_SCRIPT, type: SCRIPT.CLOSED },
    { code: CLIENT_WORDS, number: CLIENT_SCRIPT, type: SCRIPT.CLOSED, flags: SCRIPTF.CLIENTSIDE }, { code: MOVE_WORDS, number: MOVE_SCRIPT, type: SCRIPT.CLOSED },
    { code: ENTER_WORDS, number: ENTER_SCRIPT, type: SCRIPT.ENTER },
    { name: SETUP_SCRIPT, code: SETUP_WORDS, type: SCRIPT.CLOSED, flags: SCRIPTF.CLIENTSIDE }];
  return pk3([
    { name: "maps/MAP01.wad", data: wad(mapLumps("MAP01", m, { behavior: acsScripts(scripts, STRINGS, { enhanced: true }) })) },
    { name: "DECORATE", data: DECORATE },
    { name: "cvarinfo.txt", data: CVARS.map((s) => `user int ${s} = -7;\n`).join("") },
  ]);
}

// [Doruk-Aksoy] What each client should read: before the move both barrels and the copy hold theirs; after it A holds the wide index and the narrow one is free.
export const WANT = {
  set: { ia: INDEX.narrow, ib: INDEX.wide, ifx: 1, i3: true, iset: 0 },
  moved: { ia: INDEX.wide, ib: 0, ifx: 1, i3: false, iset: 0 },
};

// [Doruk-Aksoy] What is wrong with one client's reads against `want`; i3 is a reference, so only whether it names an actor is compared.
export function judgeReads(who, got, want) {
  const faults = [];
  for (const k of ["ia", "ib", "ifx", "iset"])
    if (got[k] !== want[k]) faults.push(`${who} read ${k} ${got[k]}, not ${want[k]}`);
  if ((got.i3 !== 0 && got.i3 !== -7 && Number.isFinite(got.i3)) !== want.i3)
    faults.push(`${who} read index ${INDEX.narrow}'s holder as ${got.i3}, ${want.i3 ? "not an actor" : "not none"}`);
  return faults;
}

// [Doruk-Aksoy] The index a client's setup script last stored, -7 before it runs.
const readSetup = async (c, exec) => Number(/is "(-?\d+)"/.exec(String(await exec(c, "zx_isetup")))?.[1]);

// [Doruk-Aksoy] What is wrong with a setup read.
export const setupFaults = (who, got) => (got !== INDEX.setup ? [`${who}'s ClientSetup read its index as ${got}, not ${INDEX.setup}`] : []);

// [Doruk-Aksoy] What is wrong with one client's reads of both players' bodies, by the index each was found under.
export const playerFaults = (who, got) => [0, 1].filter((n) => got[`ip${n}`] !== INDEX.player + n)
  .map((n) => `${who} read player ${n}'s body, found by index ${INDEX.player + n}, as index ${got[`ip${n}`]}`);

// [Doruk-Aksoy] One client's user cvars, read one at a time, as each is a console line of its own.
async function readCvars(c, exec) {
  const got = {};
  for (const k of ["ia", "ib", "ifx", "i3", "iset", "ip0", "ip1"]) got[k] = Number(/is "(-?\d+)"/.exec(String(await exec(c, `zx_${k}`)))?.[1]);
  return got;
}

export async function judgeNetplay(set, label, _opts = {}, deps = {}) {
  const { exec = cap.exec, waitTics = cap.waitTics, join = addClient } = deps;
  const sc = set.server.c;
  const [player] = set.clients;
  const ask = async () => { await exec(sc, `puke ${SEND_SCRIPT}`); await waitTics(sc, 35); };
  await waitTics(sc, 35);
  await exec(sc, `puke ${SET_SCRIPT}`);
  await waitTics(sc, 10);
  await ask();
  const faults = judgeReads("the player's client", await readCvars(player.c, exec), WANT.set);
  faults.push(...setupFaults("the player's client", await readSetup(player.c, exec)));
  const late = await join(set, { role: "latejoin" });
  await waitTics(sc, 35);
  await ask();
  const lateReads = await readCvars(late.c, exec);
  faults.push(...judgeReads("the late joiner", lateReads, WANT.set), ...playerFaults("the late joiner", lateReads));
  faults.push(...playerFaults("the player's client", await readCvars(player.c, exec)));
  faults.push(...setupFaults("the late joiner", await readSetup(late.c, exec)));
  // [Doruk-Aksoy] The player's client drops its mirrors once (fua_csnap_remake), as netclientsetup does, and the remade setup mirror reads its index again.
  await exec(player.c, "zx_isetup -7");
  const reply = String(await exec(player.c, "fua_csnap_remake"));
  if (!REMADE_RE.test(reply)) faults.push(`the player's fua_csnap_remake dropped nothing ("${reply.trim()}")`);
  await waitTics(sc, 35);
  faults.push(...setupFaults("the player's remade mirror", await readSetup(player.c, exec)));
  await exec(sc, `puke ${MOVE_SCRIPT}`);
  await waitTics(sc, 10);
  await ask();
  faults.push(...judgeReads("the player's client after the move", await readCvars(player.c, exec), WANT.moved));
  faults.push(...judgeReads("the late joiner after the move", await readCvars(late.c, exec), WANT.moved));
  return { line: faults.length ? `FAIL ${label}: ${faults.join("; ")}` : `PASS ${label}: each client, a late joiner too, read the server's indices narrow and wide, found the indexed copy, followed the move, read both players' bodies as indexed, and was refused its own set; ClientSetup read the index on new and remade mirrors`, failed: faults.length ? 1 : 0 };
}

export const CONFIGS = onSnapshots([{ name: "snap3", players: 1, serverCvars: { fua_snap_nolegacy: 3 } }]);

runScenarioIfMain(import.meta.url, () => ({ name: "netactorindex", wad: buildNetIndexPk3(), maps: ["MAP01"], configs: CONFIGS, judgeNetplay }), compareNetplay);
