// [Kaori-Chani] Monsters that each make an effect every second and three quarters, a tic apart,
// while one client stands still for over a second, several times: exit 0 when it made every effect
// the other client did, once.
//
// usage:  node scenarios/netstallmarks.mjs
import { UdmfMap, wad, mapLumps, pk3 } from "../src/udmf.mjs";
import { acsScripts, PCD, SCRIPT, SCRIPTF } from "../src/acs.mjs";
import { runScenarioIfMain, compareNetplay } from "../src/template.mjs";
import * as cap from "../src/capture.mjs";
import { addPlayerStarts, result } from "../src/netacs.mjs";
import { readEngineLog, SNAP_SERVER_CVARS } from "../src/netplay.mjs";

// [Kaori-Chani] A stall of 42 tics, past a second and under the 64 a client makes up, and the tics
// between two of them.
export const STALL_MS = 1200, STALLS = 4, BETWEEN = 110;
// [Kaori-Chani] A loop longer than a stall, its effects spread over the monsters' loops.
export const PERIOD = 60, MONSTERS = 12;
const each = [...Array(MONSTERS).keys()];
const monster = (k) => `ZxStallMonster${k}`, mark = (k) => `ZxStallMark${k}`;
export const DECORATE = each.map((k) => `
Actor ${monster(k)} ${20700 + k}\n{\n  Radius 16\n  Height 56\n  States\n  {\n  Spawn:
    TROO A -1\n    Stop\n  Go:\n    TROO C ${1 + k * PERIOD / MONSTERS}\n  Run:
    TROO A ${PERIOD - 1}
    TROO B 1 A_SpawnItemEx("${mark(k)}", 0, 0, 0, 0, 0, 0, 0, SXF_NOCHECKPOSITION | SXF_CLIENTSIDE)
    Goto Run\n  }\n}
Actor ${mark(k)}\n{\n  +CLIENTSIDEONLY\n  +NOINTERACTION\n  States\n  {\n  Spawn:\n    TNT1 A -1
    Stop\n  }\n}`).join("\n");

const STRINGS = ["Go", "Spawn", "zxmarks", " ", ...each.map(mark)];
const str = (s) => [PCD.PUSHNUMBER, STRINGS.indexOf(s)], num = (n) => [PCD.PUSHNUMBER, n];
const FIRST_TID = 50;
const setAll = (state) => [...each.flatMap((k) => [...num(FIRST_TID + k), ...str(state), ...num(1),
  PCD.SETACTORSTATE, PCD.DROP]), PCD.TERMINATE];
const count = [PCD.BEGINPRINT, ...str("zxmarks"), PCD.PRINTSTRING, ...each.flatMap((k) =>
  [...str(" "), PCD.PRINTSTRING, ...str(mark(k)), ...num(0), PCD.THINGCOUNTNAME, PCD.PRINTNUMBER]),
  PCD.ENDLOG, PCD.TERMINATE];
export const SCRIPTS = [
  { number: 1, type: SCRIPT.CLOSED, code: setAll("Go") },
  { number: 2, type: SCRIPT.CLOSED, code: setAll("Spawn") },
  { number: 3, type: SCRIPT.CLOSED, flags: SCRIPTF.CLIENTSIDE | SCRIPTF.NET, code: count },
];

export function buildStallMarksPk3() {
  const m = new UdmfMap();
  m.room(0, 0, 2048, 1024, { heightfloor: 0, heightceiling: 256, texturefloor: "FLOOR4_8",
    textureceiling: "CEIL3_5", lightlevel: 192 }, () => ({ side: { texturemiddle: "STARTAN2" } }));
  m.thing({ x: 900, y: 128, angle: 90, type: 1 });
  addPlayerStarts(m, [[1000, 128], [1100, 128], [1200, 128]]);
  each.forEach((k) => m.thing({ x: 200 + 140 * k, y: 700, angle: 270, type: 20700 + k,
    id: FIRST_TID + k }));
  return pk3([{ name: "maps/MAP01.wad",
    data: wad(mapLumps("MAP01", m, { behavior: acsScripts(SCRIPTS, STRINGS) })) },
  { name: "decorate.txt", data: DECORATE }]);
}

// [Kaori-Chani] Each monster's effects by a client's newest count, null where it told none.
export function marksOf(text) {
  const row = [...String(text ?? "").matchAll(/zxmarks((?: \d+)+)/g)].at(-1);
  return row ? row[1].trim().split(" ").map(Number) : null;
}

// [Kaori-Chani] What the stalled client's effects lack or have over the other's, and a run whose
// other client made too few to have any in the stalls.
export function markFaults(stalled, other, least) {
  if (!stalled || !other) return ["a client told no count"];
  const few = Math.min(...other);
  if (few < least) return [`a monster made ${few} effects on the other client, under ${least}`];
  const over = (d) => other.reduce((n, v, k) => n + Math.max(0, d * (stalled[k] - v)), 0);
  const faults = [];
  if (over(-1)) faults.push(`${over(-1)} of ${other.reduce((a, b) => a + b)} effects never made`);
  if (over(1)) faults.push(`${over(1)} effects made over`);
  return faults;
}

export async function judgeNetplay(set, label) {
  const sc = set.server.c, [player] = set.clients;
  await cap.exec(sc, "puke 1", { quietMs: 60 });
  await cap.waitTics(sc, 40);
  for (let i = 0; i < STALLS; i++) {
    await cap.exec(player.c, `fua_debug_framestall_us ${STALL_MS * 1000}`, { quietMs: 60 });
    await cap.exec(player.c, "fua_debug_framestall_us 0", { quietMs: 60 });
    await cap.waitTics(sc, BETWEEN);
  }
  await cap.exec(sc, "puke 2", { quietMs: 60 });
  await cap.waitTics(sc, 40);
  for (const m of set.clients) await cap.exec(m.c, "puke 3", { quietMs: 100 });
  await cap.waitTics(sc, 20);
  const [stalled, other] = set.clients.map((m) => marksOf(readEngineLog(m.inst)));
  return result(label, markFaults(stalled, other, Math.floor(STALLS * BETWEEN / PERIOD)),
    "the client that stood still made every effect the other did");
}

const base = { players: 1, observers: 1, serverCvars: { ...SNAP_SERVER_CVARS } };
export const CONFIGS = [
  { name: "snap3", ...base },
  { name: "snap3threaded", ...base, threaded: true },
];

runScenarioIfMain(import.meta.url, () => ({ name: "netstallmarks", wad: buildStallMarksPk3(),
  maps: ["MAP01"], configs: CONFIGS, judgeNetplay }), compareNetplay);
