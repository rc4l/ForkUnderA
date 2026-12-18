// [Kaori-Chani] A scripted marine a puked script gives the imp's sprite; exit 0 when the server
// draws it as TROO and at level 3 every client draws its mirror the same.
//
// usage:  node scenarios/netmarinesprite.mjs
import { UdmfMap, wad, mapLumps, pk3 } from "../src/udmf.mjs";
import { acsScripts, PCD, SCRIPT } from "../src/acs.mjs";
import { runScenarioIfMain, compareNetplay } from "../src/template.mjs";
import * as cap from "../src/capture.mjs";
import { addPlayerStarts, actorRows, who, result } from "../src/netacs.mjs";
import { SNAP_SERVER_CVARS, LEGACY_SERVER_CVARS } from "../src/netplay.mjs";

export const MARINE = "ScriptedMarine", MARINE_ED = 9100, MARINE_TID = 28;
// [Kaori-Chani] p_acs.h's PCD_SETMARINESPRITE, which takes a TID, then a class name's string.
export const PCD_SETMARINESPRITE = 249;
// [Kaori-Chani] The class whose sprite the marine takes, and its sprite before and after.
export const SOURCE = "DoomImp", PLAIN = "PLAY", WANT = "TROO";
// [Kaori-Chani] The server's tics from the puke to the judging.
export const JUDGE_TICS = 35;
export const ROOM = [1024, 1024], MARINE_SPOT = [256, 512];
export const STRINGS = [SOURCE];

// [Kaori-Chani] Script 1, puked on the server, gives the marine its sprite.
export const SCRIPTS = [
  { number: 1, type: SCRIPT.CLOSED,
    code: [PCD.PUSHNUMBER, MARINE_TID, PCD.PUSHNUMBER, 0, PCD_SETMARINESPRITE, PCD.TERMINATE] },
];

// [Kaori-Chani] The marine stands dormant, so it neither wanders nor fights while it is judged.
export function buildMarineMap() {
  const m = new UdmfMap();
  m.room(0, 0, ROOM[0], ROOM[1], { heightfloor: 0, heightceiling: 256, texturefloor: "FLOOR4_8",
    textureceiling: "CEIL3_5", lightlevel: 192 }, () => ({ side: { texturemiddle: "STARTAN2" } }));
  m.thing({ x: 640, y: 512, angle: 180, type: 1 });
  addPlayerStarts(m, [[640, 384], [640, 640], [768, 512]]);
  m.thing({ x: MARINE_SPOT[0], y: MARINE_SPOT[1], angle: 0, type: MARINE_ED, id: MARINE_TID,
    dormant: true });
  return m;
}

export function buildMarinePk3() {
  const behavior = acsScripts(SCRIPTS, STRINGS);
  return pk3([
    { name: "maps/MAP01.wad", data: wad(mapLumps("MAP01", buildMarineMap(), { behavior })) },
  ]);
}

// [Kaori-Chani] The sprite a machine lists its marine with, its four letters, or null for none.
export function spriteOf(rows) {
  const marine = (rows || []).find((a) => a.c === MARINE);
  return marine ? String(marine.sprite ?? "").slice(0, 4) : null;
}

// [Kaori-Chani] The server's faults: no marine, or not drawn plain before and as the imp after.
export function serverFaults(before, after) {
  const faults = [];
  if (before === null || after === null) return [`it lists no ${MARINE}`];
  if (before !== PLAIN)
    faults.push(`it drew the marine as ${before} before the script, not ${PLAIN}`);
  if (after !== WANT)
    faults.push(`it drew the marine as ${after} after the script, not ${WANT}`);
  return faults;
}

// [Kaori-Chani] A client's faults where `judged`: no mirror, or one not drawn as the server's.
export function clientFaults(after, judged) {
  if (!judged) return [];
  if (after === null) return [`it lists no ${MARINE}`];
  return after === WANT ? [] : [`it drew the mirror as ${after}, not ${WANT} as the server did`];
}

// [Kaori-Chani] Whether a config's clients are judged: at level 3 with the snapshot on, which
// --matrix's level over the legacy config is not.
export const isJudged = (config) => Number(config?.serverCvars?.fua_snap_nolegacy ?? 0) >= 3
  && Number(config?.serverCvars?.fua_snap ?? 1) !== 0;

export async function judgeNetplay(set, label, ctx) {
  const sc = set.server.c;
  const before = spriteOf(await actorRows(sc, { all: true }));
  await cap.exec(sc, "puke 1", { quietMs: 100 });
  await cap.waitTics(sc, JUDGE_TICS);
  const after = spriteOf(await actorRows(sc, { all: true }));
  // [Kaori-Chani] Legacy never sends the override, so its clients are recorded rather than judged.
  const judged = isJudged(ctx?.config);
  const faults = serverFaults(before, after).map((f) => `${who(set.server)}: ${f}`);
  const named = [];
  for (const m of set.clients) {
    const drawn = spriteOf(await actorRows(m.c, { all: true }));
    faults.push(...clientFaults(drawn, judged).map((f) => `${who(m)}: ${f}`));
    named.push(`${who(m)} ${drawn ?? "none"}`);
  }
  const r = result(label, faults, `the server draws its marine as ${WANT} after the script`
    + (judged ? ", and each client its mirror the same" : ""));
  return { ...r, line: `${r.line}; marine sprites: the server ${before ?? "none"} then `
    + `${after ?? "none"}; ${named.join("; ")}` };
}

// [Kaori-Chani] Legacy as the control, whose clients are recorded, then level 3, which is judged.
export const CONFIGS = [
  { name: "legacy", players: 1, observers: 1, serverCvars: LEGACY_SERVER_CVARS },
  { name: "snap3", players: 1, observers: 1,
    serverCvars: { ...SNAP_SERVER_CVARS, fua_snap_nolegacy: 3 } },
];

runScenarioIfMain(import.meta.url, () => ({ name: "netmarinesprite", wad: buildMarinePk3(),
  maps: ["MAP01"], configs: CONFIGS, judgeNetplay }), compareNetplay);
