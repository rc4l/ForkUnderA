// [Doruk-Aksoy] What the sub-tic fields cost on the snapshot wire (features/subtic): exit 0 when 20 hunting imps with no speeds
// set send no phase, carry or timing value at all, and once the server's ACS sets each one's Missile speed (a phase they never
// reach, so they move as before) the fields take at most MAX_SHARE of the snapshot bytes and the stream grows at most MAX_GROWTH.
//
// usage:  node scenarios/netsubticcost.mjs
import { UdmfMap, wad, mapLumps, pk3 } from "../src/udmf.mjs";
import { acsScripts, callSpecial, callFunc, PCD, SCRIPT } from "../src/acs.mjs";
import { SPECIAL } from "../src/doomnums.mjs";
import { runScenarioIfMain, compareNetplay } from "../src/template.mjs";
import * as cap from "../src/capture.mjs";
import { addPlayerStarts, actorRows, result } from "../src/netacs.mjs";
import { readEngineLog, SNAP_SERVER_CVARS } from "../src/netplay.mjs";

export const IMPS = 20, FIRST_TID = 41, COLS = 5, SPACING = 160, SPEED = 2, PHASE = "Missile";
export const WINDOW_TICS = 525, SETTLE_TICS = 70, MAX_SHARE = 0.05, MAX_GROWTH = 1.25, MIN_MOVED = 10, MOVED_UNITS = 8;
export const SPEED_LOG = "zxcost_speed";
const SET_ANIM_SPEED = 24120, GET_ANIM_SPEED = 24121;
export const STRINGS = [PHASE, SPEED_LOG, " "];
const S = Object.fromEntries(STRINGS.map((s, i) => [s, i]));
export const tids = () => Array.from({ length: IMPS }, (_, i) => FIRST_TID + i);

// [Doruk-Aksoy] Script 1 has every imp hunt the player without seeing it, so they walk against their sealed room's walls and
// never attack; script 2 sets each one's Missile speed and logs the first one's as the server reads it back.
export const SCRIPTS = [
  { number: 1, type: SCRIPT.CLOSED, code: [...tids().flatMap((tid) => callSpecial(SPECIAL.Thing_Hate, [tid, 0, 2])), PCD.TERMINATE] },
  { number: 2, type: SCRIPT.CLOSED, code: [...tids().flatMap((tid) => [...callFunc(SET_ANIM_SPEED, [S[PHASE], SPEED * 65536, tid]), PCD.DROP]),
    PCD.BEGINPRINT, PCD.PUSHNUMBER, S[SPEED_LOG], PCD.PRINTSTRING, PCD.PUSHNUMBER, S[" "], PCD.PRINTSTRING,
    ...callFunc(GET_ANIM_SPEED, [S[PHASE], FIRST_TID]), PCD.PRINTNUMBER, PCD.ENDLOG, PCD.TERMINATE] },
];

// [Doruk-Aksoy] The imps' room and the player's, sharing no line, so no imp sees or hears the player.
export function buildCostMap() {
  const m = new UdmfMap();
  m.room(0, 0, 1024, 1024, { heightfloor: 0, heightceiling: 256, texturefloor: "FLOOR4_8", textureceiling: "CEIL3_5", lightlevel: 192 },
    () => ({ side: { texturemiddle: "STARTAN2" } }));
  m.room(1280, 256, 1664, 768, { heightfloor: 0, heightceiling: 256, texturefloor: "FLOOR4_8", textureceiling: "CEIL3_5", lightlevel: 192 },
    () => ({ side: { texturemiddle: "STARTAN2" } }));
  m.thing({ x: 1472, y: 512, angle: 180, type: 1 });
  addPlayerStarts(m, [[1472, 384], [1472, 640], [1568, 512]]);
  tids().forEach((tid, i) => m.thing({ x: 192 + SPACING * (i % COLS), y: 192 + SPACING * Math.floor(i / COLS), angle: 0, type: 3001, id: tid }));
  return m;
}

export function buildCostPk3() {
  const behavior = acsScripts(SCRIPTS, STRINGS);
  return pk3([{ name: "maps/MAP01.wad", data: wad(mapLumps("MAP01", buildCostMap(), { behavior })) }]);
}

// [Doruk-Aksoy] The server's snapshot sends in a log: its report lines and their kilobytes in all.
export function serverSent(text) {
  const kb = [...String(text || "").matchAll(/\[snap\] sent \d+ packets, ([\d.]+) kB \(/g)].map((m) => Number(m[1]));
  return { reports: kb.length, kB: kb.reduce((a, b) => a + b, 0) };
}

// [Doruk-Aksoy] A client's sub-tic wire lines in a log, summed: records with a phase and carry, their bytes, and timing sets.
export function subTicWire(text) {
  const rows = [...String(text || "").matchAll(/\[snap\] sub-tic wire: (\d+) records told a phase and carry \((\d+) B\) \| (\d+) sets told timing values \((\d+) B\)/g)]
    .map((m) => m.slice(1).map(Number));
  const sum = (k) => rows.reduce((a, r) => a + r[k], 0);
  return { reports: rows.length, records: sum(0), recordBytes: sum(1), sets: sum(2), setBytes: sum(3), bytes: sum(1) + sum(3) };
}

// [Doruk-Aksoy] The speed the server's script read back off the first imp, null when it logged none.
export function speedRead(text) {
  const m = [...String(text || "").matchAll(new RegExp(`${SPEED_LOG} (-?\\d+)`, "g"))].pop();
  return m ? Number(m[1]) : null;
}

// [Doruk-Aksoy] How many imps moved more than MOVED_UNITS between two reads of the server's actors.
export function impsMoved(before, after) {
  const at = new Map((before || []).filter((r) => r.c === "DoomImp").map((r) => [r.id, r]));
  return (after || []).filter((r) => r.c === "DoomImp" && at.has(r.id)
    && Math.hypot(r.x - at.get(r.id).x, r.y - at.get(r.id).y) > MOVED_UNITS).length;
}

// [Doruk-Aksoy] The judge's faults from both windows' readings: plain (no speeds), sped (the window after the speeds were set),
// told (the client's lines from the speeds' script to the sped window's end), speed and moved the server's own checks.
export function costFaults({ plain, sped, told, speed, moved }) {
  const faults = [];
  if (speed !== SPEED * 65536) faults.push(`the server read its imps' ${PHASE} speed back as ${speed}, not ${SPEED * 65536}`);
  if (moved < MIN_MOVED) faults.push(`only ${moved} of ${IMPS} imps moved while hunting, under ${MIN_MOVED}`);
  for (const [name, w] of [["plain", plain], ["sped", sped]]) {
    if (w.client.reports === 0) faults.push(`the client printed no sub-tic wire line in the ${name} window`);
    if (w.server.reports === 0 || w.server.kB <= 0) faults.push(`the server reported no snapshot bytes in the ${name} window`);
  }
  if (plain.client.bytes !== 0 || plain.client.records !== 0 || plain.client.sets !== 0)
    faults.push(`with no speed set the wire still carried ${plain.client.records} phases and carries and ${plain.client.sets} timing sets (${plain.client.bytes} B)`);
  if (told.sets < IMPS) faults.push(`the client was told timing values in ${told.sets} sets, under one for each of ${IMPS} imps`);
  if (sped.client.records === 0) faults.push("no record told a sped imp's phase and carry");
  const share = shareOf(sped), growth = growthOf(plain, sped);
  if (share > MAX_SHARE) faults.push(`the sub-tic fields took ${(100 * share).toFixed(1)}% of the snapshot bytes, over ${100 * MAX_SHARE}%`);
  if (growth > MAX_GROWTH) faults.push(`the snapshot stream grew ${growth.toFixed(2)}x with the speeds set, over ${MAX_GROWTH}x`);
  return faults;
}

export const shareOf = (w) => (w.server.kB > 0 ? w.client.bytes / (w.server.kB * 1024) : 0);
export const growthOf = (plain, sped) => (plain.server.kB > 0 ? sped.server.kB / plain.server.kB : 0);
const perSecond = (bytes) => (bytes * 35) / WINDOW_TICS;

// [Doruk-Aksoy] The readings as one line: bytes a second of the stream and of the sub-tic fields, each window.
export function costText(plain, sped) {
  return `stream ${perSecond(plain.server.kB * 1024).toFixed(0)} B/s plain, ${perSecond(sped.server.kB * 1024).toFixed(0)} B/s sped `
    + `(${growthOf(plain, sped).toFixed(2)}x) | sub-tic fields ${perSecond(plain.client.bytes).toFixed(1)} B/s plain, `
    + `${perSecond(sped.client.bytes).toFixed(1)} B/s sped (${sped.client.records} records, ${(100 * shareOf(sped)).toFixed(2)}% of the stream)`;
}

// [Doruk-Aksoy] One window: each machine's log read from its start to WINDOW_TICS later.
async function window(set) {
  const client = set.clients[0];
  const from = { s: readEngineLog(set.server.inst).length, c: readEngineLog(client.inst).length };
  await cap.waitTics(set.server.c, WINDOW_TICS);
  return { server: serverSent(readEngineLog(set.server.inst).slice(from.s)), client: subTicWire(readEngineLog(client.inst).slice(from.c)) };
}

export async function judgeNetplay(set, label) {
  const sc = set.server.c, client = set.clients[0];
  for (const m of [set.server, client]) await cap.exec(m.c, "fua_snap_stats 1", { quietMs: 120 });
  await cap.exec(sc, "puke 1", { quietMs: 100 });
  await cap.waitTics(sc, SETTLE_TICS);
  const before = await actorRows(sc);
  const early = await window(set);
  const plain = await window(set);
  const moved = impsMoved(before, await actorRows(sc));
  const toldFrom = readEngineLog(client.inst).length, serverFrom = readEngineLog(set.server.inst).length;
  await cap.exec(sc, "puke 2", { quietMs: 100 });
  await cap.waitTics(sc, SETTLE_TICS);
  const sped = await window(set);
  for (const m of [set.server, client]) await cap.exec(m.c, "fua_snap_stats 0", { quietMs: 120 });
  const told = subTicWire(readEngineLog(client.inst).slice(toldFrom));
  const speed = speedRead(readEngineLog(set.server.inst).slice(serverFrom));
  const faults = costFaults({ plain, sped, told, speed, moved });
  const text = `${costText(plain, sped)} | the plain stream a window earlier ${perSecond(early.server.kB * 1024).toFixed(0)} B/s`;
  const r = result(label, faults, text);
  return faults.length ? { ...r, line: `${r.line} [${text}]` } : r;
}

export const CONFIGS = [
  { name: "snap3", players: 1, observers: 0, serverCvars: { ...SNAP_SERVER_CVARS, fua_snap_nolegacy: 3 } },
];

runScenarioIfMain(import.meta.url, () => ({ name: "netsubticcost", wad: buildCostPk3(), maps: ["MAP01"], configs: CONFIGS, judgeNetplay }),
  compareNetplay);
