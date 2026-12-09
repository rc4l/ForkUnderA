// [Doruk-Aksoy] A_AttachLightDef, A_AttachLight and A_RemoveLight (features/attach-light): exit 0 when each station's actor holds the lights its states
// attached, offline before and after a script changes them and across a save, and on each client, a late joiner's included, by the legacy netcode and the snapshot's.
//
// usage:  node scenarios/attachlight.mjs
import fs from "node:fs";
import os from "node:os";
import path from "node:path";
import { UdmfMap, wad, mapLumps, pk3 } from "../src/udmf.mjs";
import { acsScripts, PCD } from "../src/acs.mjs";
import { runScenarioIfMain, compareOfflineAndOnline } from "../src/template.mjs";
import * as cap from "../src/capture.mjs";
import { addPlayerStarts, actorRows, who, result } from "../src/netacs.mjs";
import { addClient, SNAP_SERVER_CVARS, LEGACY_SERVER_CVARS } from "../src/netplay.mjs";

export const RED_DEF = "ZXATTACHRED", FIRST_NUM = 15180, FIRST_TID = 70, LIGHT_NEAR = 16, ROW_Y = 768;
export const GLDEFS = `pointlight ${RED_DEF}\n{\n  color 1.0 0.0 0.0\n  size 40\n}\n`;
// [Doruk-Aksoy] ZDoom's SetActorState p-code (mbfdehframes.mjs), here sending every station to its Change state.
const PCD_SETACTORSTATE = 334;
export const STRINGS = ["Change"];

const red = { r: 255, g: 0, b: 0, size1: 40 };
const point = (r, g, b, size1) => ({ r, g, b, size1 });
// [Doruk-Aksoy] Each station: what its Spawn and Change states run, and the lights it holds before the change and after; `local` is a client-side actor a server never spawns.
export const STATIONS = [
  { name: "def", spawn: [`A_AttachLightDef("d", "${RED_DEF}")`], change: ['A_RemoveLight("d")'], before: [red], after: [] },
  { name: "direct", spawn: ['A_AttachLight("l", 0, "00 ff 00", 48, 0)'], change: ['A_AttachLight("l", 0, "00 00 ff", 24, 0)'],
    before: [point(0, 255, 0, 48)], after: [point(0, 0, 255, 24)] },
  { name: "added", spawn: [], change: [`A_AttachLightDef("d", "${RED_DEF}")`, 'A_AttachLight("e", 0, "00 ff 00", 16, 0)'],
    before: [], after: [red, point(0, 255, 0, 16)] },
  // [Doruk-Aksoy] Flag 64 is a spot, which DECORATE aims along the actor's angle at pitch 0.
  { name: "spot", spawn: ['A_AttachLight("s", 0, "ff ff ff", 64, 32, 64)'], change: [],
    before: [{ ...point(255, 255, 255, 64), spot: { size2: 32, pitch: 0 } }] },
  { name: "local", local: true, spawn: ['A_AttachLight("l", 0, "ff ff 00", 32, 0)'], change: [], before: [point(255, 255, 0, 32)] },
].map((st) => ({ after: st.before, ...st }));

export const stationX = (s) => 256 + s * 256;
export const stationClass = (st) => `ZxAttach_${st.name}`;

// [Doruk-Aksoy] A station's actor: a tic to settle, its Spawn lines, then a lasting frame; its Change lines, then the same.
export function stationDecorate(st, s) {
  const run = (lines) => [...lines.map((l) => `\t\tBAL1 A 0 ${l}`), "\t\tBAL1 A -1", "\t\tStop"];
  return [`actor ${stationClass(st)} ${FIRST_NUM + s}`, "{", "\tRadius 16", "\tHeight 32", "\t+NOGRAVITY", ...(st.local ? ["\t+CLIENTSIDEONLY"] : []),
    "\tStates", "\t{", "\tSpawn:", "\t\tBAL1 A 1", ...run(st.spawn), "\tChange:", "\t\tBAL1 A 1", ...run(st.change), "\t}", "}", ""].join("\n");
}

export const DECORATE = STATIONS.map(stationDecorate).join("");

// [Doruk-Aksoy] Script 1: SetActorState(tid, "Change") for each station.
export const CHANGE_SCRIPT = [...STATIONS.flatMap((_, s) => [PCD.PUSHNUMBER, FIRST_TID + s, PCD.PUSHNUMBER, 0, PCD.PUSHNUMBER, 0, PCD_SETACTORSTATE, PCD.DROP]),
  PCD.TERMINATE];

export function buildAttachLightMap() {
  const m = new UdmfMap();
  m.room(0, 0, 256 * (STATIONS.length + 1), 1024, { heightfloor: 0, heightceiling: 256, texturefloor: "FLOOR4_8", textureceiling: "CEIL3_5", lightlevel: 128 },
    () => ({ side: { texturemiddle: "STARTAN2" } }));
  m.thing({ x: 512, y: 128, angle: 90, type: 1 });
  addPlayerStarts(m, [[384, 128], [640, 128], [768, 128]]);
  STATIONS.forEach((_, s) => m.thing({ x: stationX(s), y: ROW_Y, angle: 0, type: FIRST_NUM + s, id: FIRST_TID + s }));
  return m;
}

export function buildAttachLightPk3() {
  return pk3([
    { name: "maps/MAP01.wad", data: wad(mapLumps("MAP01", buildAttachLightMap(), { behavior: acsScripts([{ code: CHANGE_SCRIPT, open: false, number: 1 }], STRINGS) })) },
    { name: "decorate.txt", data: DECORATE },
    { name: "gldefs.txt", data: GLDEFS },
  ]);
}

// [Doruk-Aksoy] A light as the judge compares it: colour and size, and a spot's outer size and pitch.
export const describe = (l) => `${l.r},${l.g},${l.b} size ${l.size1}${l.spot ? ` spot ${l.spot.size2} pitch ${l.spot.pitch}` : ""}`;
// [Doruk-Aksoy] world.actors' light field as describe reads it.
const fromRow = (r) => ({ r: r.light.r, g: r.light.g, b: r.light.b, size1: r.light.size1,
  ...(r.light.spot ? { spot: { size2: r.light.size2, pitch: Number(r.light.spitch ?? NaN) } } : {}) });

// [Doruk-Aksoy] The drawn lights on station s in one machine's rows, described and sorted.
export const lightsAt = (rows, s) => (rows || []).filter((r) => r.c === "DynamicLight" && !r.dormant && r.light
  && Math.hypot(r.x - stationX(s), r.y - ROW_Y) <= LIGHT_NEAR).map((r) => describe(fromRow(r))).sort();

// [Doruk-Aksoy] Each station whose lights are not `phase`'s, skipping the client-side one where `server` holds no copy.
export function judgeStations(rows, phase, { withLocal = true } = {}) {
  return STATIONS.flatMap((st, s) => {
    if (st.local && !withLocal) return [];
    const want = st[phase].map(describe).sort(), held = lightsAt(rows, s);
    return JSON.stringify(want) === JSON.stringify(held) ? [] : [`${st.name} held [${held.join("; ")}] ${phase} the change, not [${want.join("; ")}]`];
  });
}

const allRows = (c) => actorRows(c, { all: 1 });
const SETTLE_TICS = 35, CHANGE_TICS = 20;

async function change(c) {
  await cap.exec(c, "puke 1");
  await cap.waitTics(c, CHANGE_TICS);
}

// [Doruk-Aksoy] A save and its load in the same engine, read a few tics after the load.
async function saveAndLoad(c, inst) {
  const file = path.join(os.tmpdir(), `attachlight-${inst.port || process.pid}.zds`).replace(/\\/g, "/");
  await cap.exec(c, `save "${file}"`, { quietMs: 600 });
  await cap.exec(c, `load "${file}"`, { quietMs: 600 });
  await cap.waitInLevel(c);
  await cap.waitTics(c, 5);
  const rows = await allRows(c);
  fs.rmSync(file, { force: true });
  return rows;
}

export async function judgeLaunch(c, inst, label) {
  await cap.waitTics(c, SETTLE_TICS);
  const faults = judgeStations(await allRows(c), "before").map((f) => `at the start: ${f}`);
  await change(c);
  faults.push(...judgeStations(await allRows(c), "after").map((f) => `after the script: ${f}`));
  faults.push(...judgeStations(await saveAndLoad(c, inst), "after").map((f) => `after a save and its load: ${f}`));
  return result(label, faults, `${STATIONS.length} stations hold their lights at the start, after the script and across a save`);
}

// [Doruk-Aksoy] Each client before the server's script and after it, then a late joiner, which gets the lights with the actors.
export async function judgeNetplay(set, label) {
  const sc = set.server.c;
  await cap.waitTics(sc, SETTLE_TICS);
  const faults = [];
  for (const m of set.clients) faults.push(...judgeStations(await allRows(m.c), "before").map((f) => `${who(m)} at the start: ${f}`));
  await change(sc);
  for (const m of set.clients) faults.push(...judgeStations(await allRows(m.c), "after").map((f) => `${who(m)} after the script: ${f}`));
  const late = await addClient(set, { role: "latejoin" });
  await cap.waitTics(sc, SETTLE_TICS);
  faults.push(...judgeStations(await allRows(late.c), "after").map((f) => `${who(late)}: ${f}`));
  return result(label, faults, `each client, a late joiner's included, holds the ${STATIONS.length} stations' lights before the script and after it`);
}

export const SIDES = [{ name: "vk" }];
export const CONFIGS = [
  { name: "legacy", players: 1, observers: 1, serverCvars: LEGACY_SERVER_CVARS },
  { name: "snap", players: 1, observers: 1, serverCvars: SNAP_SERVER_CVARS },
];

runScenarioIfMain(import.meta.url, () => ({ name: "attachlight", wad: buildAttachLightPk3(), maps: ["MAP01"], sides: SIDES, configs: CONFIGS,
  judgeLaunch, judgeNetplay }), compareOfflineAndOnline);
