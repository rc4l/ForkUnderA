// [Doruk-Aksoy] Synced actor data (FUASYNC, features/actor-sync): exit 0 when the keys a class declares read on every client as the server set them, "set" and 0 and cleared told
// [Doruk-Aksoy] apart, and an undeclared key stays the server's own; on a client there at the spawn, a late joiner, a reconnected one and remade mirrors, whose ClientSetup reads them
// [Doruk-Aksoy] on its first run, with CROWD actors changing theirs in one tic, under loss and across a map reset; a client's write to a synced key is refused with one warning and
// [Doruk-Aksoy] its own keys leave the synced ones room, a would-be cosmetic class is networked, a player class sends nothing, each bad declaration is warned of once, a client whose
// [Doruk-Aksoy] lump differs is turned away, and offline the keys are ordinary ones a savegame keeps.
//
// usage:  node scenarios/netsyncdata.mjs
import { UdmfMap, wad, mapLumps, pk3 } from "../src/udmf.mjs";
import { acsScripts, callFunc, ACSF, PCD, SCRIPT, SCRIPTF } from "../src/acs.mjs";
import { runScenarioIfMain, compareOfflineAndOnline, writeTemplateFile, MUTE } from "../src/template.mjs";
import { addPlayerStarts, onSnapshots, runSteps, withNetCopies, arriveOn, who, result } from "../src/netacs.mjs";
import { addClient, readEngineLog, joinGame } from "../src/netplay.mjs";
import * as cap from "../src/capture.mjs";
import { FN as HANDLES, logged } from "./acshandles.mjs";

const FN = { ...HANDLES, SetActorData: 24032, GetActorData: 24033, HasActorData: 24034, ClearActorData: 24035 };
const fn = (name, ...args) => callFunc(FN[name], args);

// [Doruk-Aksoy] The actors by tid: the watched one, a child class's, one whose flags would make it cosmetic, and one placed on the map, whose key an OPEN script sets.
export const WATCHED = 1, CHILD = 2, GLOW = 3, PLACED = 4, PLACED_ED = 20530;
// [Doruk-Aksoy] More actors than the 256 slots a snapshot's props share.
export const CROWD = 300, CROWD_TID = 1000;
export const crowdTids = Array.from({ length: CROWD }, (_, i) => CROWD_TID + i);
export const FIRST = { alpha: 1234567, child: -5, delta: 0x40000001, glow: 77, crowd: (tid) => tid * 3 };
export const LATER = { alpha: -1, beta: 55, crowd: (tid) => tid * -5 };
export const SAVE = "fuactl_netsyncdata.zds";
export const PLACED_VALUE = 31, UNSET = -7, CLIENT_GAMMA = 3, LOCAL_KEYS = 70, MAX_KEYS = 64;
const LOCALS = Array.from({ length: LOCAL_KEYS }, (_, i) => `local${i}`);

export const STRINGS = [" ", "alpha", "beta", "gamma", "delta", "ZxSyncMon", "ZxSyncChild", "ZxSyncGlow", "ZxSyncCrowd", "zxcensus", "zxwrite", "zxwrite left", "zxfill", "zxsetup", "zxpawn", "zxoffline", ...LOCALS];
const S = Object.fromEntries(STRINGS.map((s, i) => [s, i]));

// [Doruk-Aksoy] The lump, with one key a parent's block repeats, one block of each kind that is warned of, and a player class.
export const FUASYNC = `// the scenario's synced keys
Class ZxSyncMon { alpha beta }
Class ZxSyncChild { delta ALPHA }
class ZxSyncGlow { "alpha" }
Class ZxSyncCrowd { alpha }
Class ZxSyncMissing { alpha }
Class ZxSyncMany { k1 k2 k3 k4 k5 k6 k7 k8 k9 }
Class ZxSyncPawn { alpha }
Class ZxSyncBroken alpha }
`;
// [Doruk-Aksoy] What each of those warnings says, once on every machine, a key in whichever letter case the engine first met its name.
export const WARNINGS = [/no actor class is named ZxSyncMissing/g, /ZxSyncMany has 8 synced keys, the most a class carries, so k9 is not synced/gi,
  /ZxSyncPawn is a player class, whose keys are not synced/g, /ZxSyncGlow has synced keys, so it is networked/g, /line 9: expected '\{' after ZxSyncBroken, not 'alpha'/g];
export const REFUSED = /FUASYNC: "alpha" is a synced key of ZxSyncMon, so only the server changes it\./gi;

const SETUP = ["ClientSetup:", 'TNT1 A 0 A_ClientsideACSExecute("ZxSyncSetup")', "Stop"];
const def = (head, lines, states = []) => `actor ${head}\n{\n${lines.map((l) => `  ${l}`).join("\n")}\n${states.length
  ? `  States\n  {\n${states.map((l) => (l.endsWith(":") ? `  ${l}` : `    ${l}`)).join("\n")}\n  }\n` : ""}}\n`;
const STILL = ["Radius 4", "Height 8", "+NOGRAVITY"];
export const DECORATE = [
  def("ZxSyncMon", STILL, ["Spawn:", "POSS A -1", "Stop", ...SETUP]),
  def("ZxSyncChild : ZxSyncMon", []),
  def("ZxSyncGlow", ["+CLIENTSIDEONLY", "+NOINTERACTION"], ["Spawn:", "BON1 A -1", "Stop", ...SETUP]),
  def("ZxSyncCrowd", STILL, ["Spawn:", "BON1 A -1", "Stop", ...SETUP]),
  def("ZxSyncMany", STILL, ["Spawn:", "TNT1 A -1", "Stop"]),
  def("ZxSyncPawn : DoomPlayer", ['Player.DisplayName "Sync"']),
].join("\n");

const say = (tag, values) => [PCD.BEGINPRINT, PCD.PUSHNUMBER, S[tag], PCD.PRINTSTRING, ...values.flatMap((v) => [PCD.PUSHNUMBER, S[" "], PCD.PRINTSTRING, ...v, PCD.PRINTNUMBER]), PCD.ENDLOG];
const of = (tid) => fn("GetActorHandle", tid);
const set = (tid, key, value) => fn("SetActorData", of(tid), S[key], value);
const put = (tid, key, value) => [...set(tid, key, value), PCD.DROP];
const clear = (tid, ...keys) => [...fn("ClearActorData", of(tid), ...keys.map((k) => S[k])), PCD.DROP];
const get = (tid, key) => fn("GetActorData", of(tid), S[key], UNSET);
const has = (tid, key) => fn("HasActorData", of(tid), S[key]);
const sum = (terms) => [PCD.PUSHNUMBER, 0, ...terms.flatMap((t) => [...t, PCD.ADD])];
// [Doruk-Aksoy] How many of the crowd read `value(tid)`.
const crowdReads = (value) => sum(crowdTids.map((tid) => [...get(tid, "alpha"), PCD.PUSHNUMBER, value(tid), PCD.EQ]));
const spawn = (cls, x, y, tid) => [...callFunc(ACSF.SpawnForced, [S[cls], x << 16, y << 16, 0, tid, 0]), PCD.DROP];
const end = (...words) => [...words.flat(), PCD.TERMINATE];

export const SPAWN = 1, SET = 2, CHANGE = 3, SET_BETA = 4, SET_PAWN = 5, CENSUS = 10, WRITE = 11, FILL = 12, PAWN = 13, OFFLINE = 14;
// [Doruk-Aksoy] What the census logs, in order.
export const CENSUS_NAMES = ["watched has alpha", "watched alpha", "watched has beta", "watched beta", "watched has gamma", "child alpha", "child delta", "glow alpha", "placed alpha", "crowd first", "crowd later"];

// [Doruk-Aksoy] The server's scripts; the clients' run through START but ZxSyncSetup, which each copy's ClientSetup starts and which logs its tid, whether alpha is set and its value.
export const SCRIPTS = [
  { number: 20, type: SCRIPT.OPEN, code: end(put(PLACED, "alpha", PLACED_VALUE)) },
  { number: SPAWN, code: end(spawn("ZxSyncMon", 512, 256, WATCHED), spawn("ZxSyncChild", 576, 256, CHILD), spawn("ZxSyncGlow", 640, 256, GLOW),
    ...crowdTids.map((tid, i) => spawn("ZxSyncCrowd", 64 + (i % 30) * 64, 512 + Math.floor(i / 30) * 48, tid))) },
  { number: SET, code: end(put(WATCHED, "alpha", FIRST.alpha), put(WATCHED, "beta", 0), put(WATCHED, "gamma", 9), put(CHILD, "alpha", FIRST.child), put(CHILD, "delta", FIRST.delta),
    put(GLOW, "alpha", FIRST.glow), ...crowdTids.map((tid) => put(tid, "alpha", FIRST.crowd(tid)))) },
  { number: CHANGE, code: end(put(WATCHED, "alpha", LATER.alpha), clear(WATCHED, "beta"), ...crowdTids.map((tid) => put(tid, "alpha", LATER.crowd(tid)))) },
  { number: SET_BETA, code: end(put(WATCHED, "beta", LATER.beta)) },
  { number: SET_PAWN, code: end(fn("SetActorData", of(0), S.alpha, 8), PCD.DROP) },
  { number: CENSUS, flags: SCRIPTF.BUSY, code: end(say("zxcensus", [has(WATCHED, "alpha"), get(WATCHED, "alpha"), has(WATCHED, "beta"), get(WATCHED, "beta"), has(WATCHED, "gamma"),
    get(CHILD, "alpha"), get(CHILD, "delta"), get(GLOW, "alpha"), get(PLACED, "alpha"), crowdReads(FIRST.crowd), crowdReads(LATER.crowd)])) },
  // [Doruk-Aksoy] Two refused writes and a refused clear, then the key; its own key set, everything cleared, and what is left; its own key again.
  { number: WRITE, code: end(say("zxwrite", [set(WATCHED, "alpha", 999), set(WATCHED, "alpha", 998), get(WATCHED, "alpha"), set(WATCHED, "gamma", CLIENT_GAMMA), get(WATCHED, "gamma")]),
    clear(WATCHED, "alpha"), clear(WATCHED), say("zxwrite left", [has(WATCHED, "alpha"), has(WATCHED, "gamma")])) },
  { number: FILL, flags: SCRIPTF.BUSY, code: end(say("zxfill", [sum(LOCALS.map((k) => set(WATCHED, k, 1)))])) },
  { number: PAWN, code: end(say("zxpawn", [get(0, "alpha")])) },
  { number: OFFLINE, code: end(say("zxoffline", [set(WATCHED, "alpha", 999), get(WATCHED, "alpha")])) },
].map((s) => ({ type: SCRIPT.CLOSED, ...s }));

export const scripts = () => [...withNetCopies(SCRIPTS, [SET_PAWN, CENSUS, WRITE, FILL, PAWN]),
  { name: "ZxSyncSetup", code: end(say("zxsetup", [[248], has(0, "alpha"), get(0, "alpha")])), type: SCRIPT.CLOSED, flags: SCRIPTF.CLIENTSIDE }];

export function buildMap() {
  const m = new UdmfMap();
  m.room(0, 0, 2048, 1024, { heightfloor: 0, heightceiling: 256, texturefloor: "FLOOR4_8", textureceiling: "CEIL3_5", lightlevel: 192 }, () => ({ side: { texturemiddle: "STARTAN2" } }));
  m.thing({ x: 512, y: 96, angle: 90, type: 1 });
  addPlayerStarts(m, [[384, 96], [640, 96], [768, 96]]);
  m.thing({ x: 704, y: 256, angle: 270, type: PLACED_ED, id: PLACED });
  return m;
}

export const buildSyncPk3 = (lump = FUASYNC) => pk3([
  { name: "maps/MAP01.wad", data: wad(mapLumps("MAP01", buildMap(), { behavior: acsScripts(scripts(), STRINGS) })) },
  { name: "decorate.txt", data: DECORATE },
  { name: "mapinfo.txt", data: `DoomEdNums\n{\n  ${PLACED_ED} = ZxSyncMon\n}\nGameInfo\n{\n  PlayerClasses = "ZxSyncPawn"\n}\n` },
  { name: "fuasync.txt", data: lump },
]);

// [Doruk-Aksoy] What a census should read: after SET or after CHANGE, `beta` as SET_BETA left it, gamma on the machine that set it, and the placed actor alone when `placedOnly`.
export function censusWant(phase, { beta, gamma = false, placedOnly = false } = {}) {
  if (placedOnly) return [0, UNSET, 0, UNSET, 0, UNSET, UNSET, UNSET, PLACED_VALUE, 0, 0];
  const later = phase === "later", b = beta ?? (later ? null : 0);
  return [1, later ? LATER.alpha : FIRST.alpha, b === null ? 0 : 1, b ?? UNSET, gamma ? 1 : 0, FIRST.child, FIRST.delta, FIRST.glow, PLACED_VALUE, later ? 0 : CROWD, later ? CROWD : 0];
}

// [Doruk-Aksoy] What is wrong with one machine's census.
export function censusFaults(text, want) {
  const got = logged(text, "zxcensus");
  if (!got) return [`it logged no census (${String(text).trim().slice(0, 100)})`];
  return CENSUS_NAMES.flatMap((n, i) => (got[i] === want[i] ? [] : [`${n} read ${got[i]}, not ${want[i]}`]));
}

// [Doruk-Aksoy] Each run of ZxSyncSetup in a log, as [tid, has, value].
export const setupLines = (text) => [...String(text).matchAll(/zxsetup (-?\d+) (-?\d+) (-?\d+)/g)].map((m) => m.slice(1).map(Number));

// [Doruk-Aksoy] What is wrong with the ClientSetup runs of copies made once every key was set: each actor once, with its key already there.
export function setupFaults(lines, phase = "later") {
  const now = phase === "later" ? LATER : FIRST;
  const want = new Map([[WATCHED, now.alpha], [CHILD, FIRST.child], [GLOW, FIRST.glow], [PLACED, PLACED_VALUE], ...crowdTids.map((t) => [t, now.crowd(t)])]);
  const faults = [], off = [];
  for (const [tid, value] of want) {
    const runs = lines.filter((l) => l[0] === tid);
    if (runs.length !== 1 || runs[0][1] !== 1 || runs[0][2] !== value) off.push(`tid ${tid} ${runs.map((r) => `${r[1]}/${r[2]}`).join(" and ") || "never"}, not 1/${value}`);
  }
  if (off.length) faults.push(`${off.length} copies' ClientSetup read their key wrong: ${off.slice(0, 3).join("; ")}`);
  return faults;
}

// [Doruk-Aksoy] What is wrong with a client's writes: the synced key's refused, its own key's taken, and clearing every key leaving the synced one.
export function writeFaults(text, alpha) {
  const got = [...(logged(text, "zxwrite") || []), ...(logged(text, "zxwrite left") || [])], want = [0, 0, alpha, 1, CLIENT_GAMMA, 1, 0];
  return want.every((v, i) => got[i] === v) ? [] : [`its writes gave ${got.join(" ") || "nothing"}, not ${want.join(" ")}`];
}

// [Doruk-Aksoy] What is wrong with how often a log holds each load-time warning.
export function warningFaults(text) {
  return WARNINGS.flatMap((w) => { const n = (String(text).match(w) || []).length; return n === 1 ? [] : [`it warned ${n} times, not once, of ${w.source}`]; });
}

// [Doruk-Aksoy] What is wrong with the classifier's row for the would-be cosmetic class.
export function glowFaults(text) {
  const row = (String(text).split("\n").find((l) => l.trim().startsWith("ZxSyncGlow:")) || "").trim();
  return /networked/i.test(row) && !/\binert\b/.test(row) ? [] : [`the classifier made ZxSyncGlow "${row || "nothing"}", not networked`];
}

// [Doruk-Aksoy] Offline: the keys as written, a write to a declared one taken, and all of it back after a savegame.
export async function judgeLaunch(c, inst, label) {
  const faults = warningFaults(readEngineLog(inst));
  await cap.waitTics(c, 5);
  for (const n of [SPAWN, SET, CHANGE, SET_BETA]) { await cap.exec(c, `puke ${n}`, { quietMs: 60 }); await cap.waitTics(c, 5); }
  const want = censusWant("later", { beta: LATER.beta, gamma: true });
  const census = async (when) => faults.push(...censusFaults(await cap.exec(c, `puke ${CENSUS}`, { quietMs: 400 }), want).map((f) => `${when}: ${f}`));
  await census("as set");
  await cap.exec(c, `save ${SAVE}`, { quietMs: 600 });
  const own = logged(await cap.exec(c, `puke ${OFFLINE}`, { quietMs: 400 }), "zxoffline") || [];
  if (own[0] !== 1 || own[1] !== 999) faults.push(`a write to a declared key gave ${own.join(" ") || "nothing"}, not 1 999`);
  await cap.exec(c, `load ${SAVE}`, cap.SLOW_COMMAND);
  await cap.waitInLevel(c);
  await cap.waitTics(c, 10);
  await census("after the savegame");
  return result(label, faults, "every key read as written, before and after a savegame, and each bad declaration was warned of once");
}

const TICS = 70;
const settle = async (sc, clients, tics = TICS) => { await cap.waitTics(sc, tics); for (const m of clients) await cap.waitTics(m.c, 20); };

async function judgeReset(set, label) {
  const sc = set.server.c;
  await settle(sc, set.clients);
  const faults = [], census = async (when) => {
    const logs = await runSteps(set, [{ script: CENSUS, tags: ["c"] }], { by: set.server });
    for (const [m, l] of logs) faults.push(...censusFaults(l.c, censusWant("first", { placedOnly: true })).map((f) => `${who(m)} ${when}: ${f}`));
  };
  await census("before the reset");
  const from = set.clients.map((m) => readEngineLog(m.inst).length);
  await cap.exec(sc, "resetmap");
  await settle(sc, set.clients);
  await census("after the reset");
  set.clients.forEach((m, i) => {
    const bad = setupLines(readEngineLog(m.inst).slice(from[i])).filter((l) => l[1] !== 1 || l[2] !== PLACED_VALUE);
    if (bad.length) faults.push(`${who(m)}: a copy made at the reset read ${bad[0].join("/")} in its ClientSetup`);
  });
  return result(label, faults, "the placed actor's key read as the server's on every machine before and after the map reset");
}

// [Doruk-Aksoy] A client whose FUASYNC lump alone differs must be turned away.
async function judgeMismatch(set, label) {
  const other = writeTemplateFile("netsyncdata-other", buildSyncPk3(FUASYNC.replace("{ alpha beta }", "{ beta alpha }")));
  try {
    await addClient(set, { role: "latejoin", files: [other] }, { timeoutMs: 20000 });
  } catch (e) {
    const text = `${e.message}\n${readEngineLog(set.clients.at(-1).inst)}`;
    return result(label, /authentication failed/i.test(text) ? [] : [`it failed with "${e.message.slice(0, 200)}", not an authentication failure`], "a client whose lump differs failed authentication");
  }
  return result(label, ["a client whose lump differs joined"], "");
}

export async function judgeNetplay(set, label, { config } = {}) {
  if (config?.survival) return judgeReset(set, label);
  if (config?.mismatch) return judgeMismatch(set, label);
  const sc = set.server.c, player = set.clients.find((m) => m.role === "player"), observer = set.clients.find((m) => m.role === "observer");
  const faults = [], add = (m, found) => faults.push(...found.map((f) => `${who(m)}${f.startsWith("(") ? " " : ": "}${f}`));
  const puke = async (n) => { await cap.exec(sc, `puke ${n}`, { quietMs: 100 }); await settle(sc, set.clients); };
  const on = (step, opts = {}) => runSteps(set, [{ tags: ["t"], ...step }], { by: set.server, ...opts });
  const census = async (when, phase, opts = {}) => {
    for (const [m, l] of await on({ script: CENSUS }, opts))
      add(m, censusFaults(l.t, censusWant(phase, { beta: opts.beta, gamma: m === set.server })).map((f) => `(${when}) ${f}`));
  };
  for (const m of [set.server, ...set.clients]) add(m, warningFaults(readEngineLog(m.inst)));
  await cap.waitTics(sc, 10);
  await puke(SPAWN);
  await puke(SET);
  await census("set", "first");
  await puke(CHANGE);
  await census("changed", "later");
  add(set.server, glowFaults(await cap.exec(sc, "fua_snap_cosmetics zxsyncglow", { quietMs: 400 })));

  // [Doruk-Aksoy] The clients' own writes, then as many local keys as they get, past which the server's cleared key still has room.
  for (const [m, l] of await on({ script: WRITE, server: false }, { server: false })) add(m, writeFaults(l.t, LATER.alpha));
  for (const [m, l] of await on({ script: FILL, server: false }, { server: false })) {
    const filled = (logged(l.t, "zxfill") || [])[0];
    if (filled !== MAX_KEYS - 2) add(m, [`it took ${filled} local keys, not ${MAX_KEYS - 2}`]);
  }
  await puke(SET_BETA);
  const beta = LATER.beta;
  await census("filled", "later", { beta });
  for (const m of set.clients) {
    const n = (readEngineLog(m.inst).match(REFUSED) || []).length;
    if (n !== 1) add(m, [`it warned ${n} times, not once, of its refused writes`]);
  }

  // [Doruk-Aksoy] The player's own pawn: the server's key on it reaches nobody, its own client nor the observer watching; not under loss, which loses the player's puke.
  if (!config?.loss) await runSteps(set, [{ script: SET_PAWN, tags: ["t"], clients: false }], { by: player }, { waitTics: async (c, n) => cap.waitTics(c, Math.min(n, 20)) });
  for (const [m, l] of config?.loss ? [] : await runSteps(set, [{ script: PAWN, tags: ["t"] }], { by: player })) {
    const got = (logged(l.t, "zxpawn") || [])[0], want = m === set.server ? 8 : UNSET;
    if (got !== want) add(m, [`the player's pawn read ${got}, not ${want}`]);
  }

  // [Doruk-Aksoy] Copies made late: a reconnected client's, a late joiner's and the observer's own made again.
  const late = async (m, when, act) => {
    const from = m ? readEngineLog(m.inst).length : 0;
    const member = await act() || m;
    await settle(sc, set.clients);
    add(member, setupFaults(setupLines(readEngineLog(member.inst).slice(from))).map((f) => `(${when}) ${f}`));
    await census(when, "later", { on: [member], server: false, beta });
  };
  await late(player, "reconnected", async () => {
    await cap.exec(player.c, "reconnect", cap.SLOW_COMMAND);
    if (!(await arriveOn(player, "MAP01"))) faults.push("the player never came back from reconnect");
    await joinGame(player, sc);
  });
  if (observer) await late(observer, "remade", async () => {
    const reply = await cap.exec(observer.c, "fua_csnap_remake", { quietMs: 100 });
    if (!/mirrors dropped/.test(reply)) faults.push(`the observer's fua_csnap_remake dropped nothing ("${reply.trim()}")`);
  });
  await late(null, "late", () => addClient(set, { role: "latejoin", ...(config?.lateLink || {}) }));
  return result(label, faults, `${CROWD + 4} actors' synced keys read as the server's on every client, a late joiner's, a reconnected one's and remade copies' at their ClientSetup too`);
}

const LEVEL3 = { fua_snap_nolegacy: 3 };
export const CONFIGS = onSnapshots([
  { name: "snap3", players: 1, observers: 1, serverCvars: LEVEL3 },
  // [Doruk-Aksoy] One datagram in five lost each way: an enter or a change lost with its keys is sent again.
  { name: "snap3loss", players: 1, observers: 1, lag: "100,100", loss: "20,20", lateLink: { lag: 100, loss: 20 }, serverCvars: LEVEL3 },
  { name: "snap3reset", players: 1, observers: 1, survival: true, serverCvars: { ...LEVEL3, survival: 1, sv_survivalcountdowntime: 600, compat_resetglobalvarsonmapreset: 1 } },
  { name: "mismatch", players: 1, mismatch: true, serverCvars: LEVEL3 },
]);
export const SIDES = [{ name: "vk", launchCvars: { ...MUTE } }];

runScenarioIfMain(import.meta.url, () => ({ name: "netsyncdata", wad: buildSyncPk3(), maps: ["MAP01"], sides: SIDES, configs: CONFIGS, judgeLaunch, judgeNetplay }), compareOfflineAndOnline);
