// [Doruk-Aksoy] Strife's quest log on a dedicated server, which has no console buffer: exit 0 when the server starts a map whose SBARINFO is
// based on Strife (G_InitNew sets every player's log) and survives SendToCommunicator setting the player's log in play, before and after a late join.
//
// usage:  node scenarios/netstrifelog.mjs
import { UdmfMap, wad, mapLumps, pk3 } from "../src/udmf.mjs";
import { acsScripts, PCD, SCRIPT, SCRIPTF, callSpecial } from "../src/acs.mjs";
import { SPECIAL } from "../src/doomnums.mjs";
import { runScenarioIfMain, compareNetplay } from "../src/template.mjs";
import { netJudge, onSnapshots, addPlayerStarts } from "../src/netacs.mjs";

export const STRINGS = ["Communicator", "sl"];
const S = Object.fromEntries(STRINGS.map((s, i) => [s, i]));
// [Doruk-Aksoy] The log lump SendToCommunicator 5 reads, and a status bar based on Strife's, which makes G_InitNew set the log on a Freedoom map.
export const LOG_TEXT = "ZX strife log five", SBARINFO = "base Strife;\n";

// [Doruk-Aksoy] Script 1, NET so the player's client runs it on the server: gives the activator a Communicator, sends voice 5 with its log, then logs "sl".
export const LOG_SCRIPT = [PCD.PUSHNUMBER, S.Communicator, PCD.PUSHNUMBER, 1, PCD.GIVEINVENTORY,
  ...callSpecial(SPECIAL.SendToCommunicator, [5, 0, 0, 0]), PCD.BEGINPRINT, PCD.PUSHNUMBER, S.sl, PCD.PRINTSTRING, PCD.ENDLOG, PCD.TERMINATE];

export function buildStrifeLogPk3() {
  const m = new UdmfMap();
  m.room(0, 0, 512, 512, { heightfloor: 0, heightceiling: 128, texturefloor: "FLOOR4_8", textureceiling: "CEIL3_5", lightlevel: 192 }, () => ({ side: { texturemiddle: "STARTAN2" } }));
  m.thing({ x: 256, y: 64, angle: 90, type: 1 });
  addPlayerStarts(m, [[128, 64], [384, 64]]);
  const behavior = acsScripts([{ code: LOG_SCRIPT, type: SCRIPT.CLOSED, number: 1, flags: SCRIPTF.NET }], STRINGS);
  return pk3([
    { name: "maps/MAP01.wad", data: wad(mapLumps("MAP01", m, { behavior })) },
    { name: "sbarinfo.txt", data: SBARINFO },
    { name: "log5.txt", data: LOG_TEXT },
  ]);
}

// [Doruk-Aksoy] The server's script reached its log after SendToCommunicator; the clients run nothing of their own.
export function judgeMachine(logs, member) {
  if (member.role !== "server") return [];
  return /\bsl\b/.test(logs.sl || "") ? [] : [`script 1 never logged past SendToCommunicator (${String(logs.sl || "").trim().slice(0, 100)})`];
}

export const STEPS = [{ script: 1, tags: ["sl"], clients: false }];

export const judgeNetplay = netJudge({ steps: STEPS, after: STEPS, judge: judgeMachine,
  passed: "the server started the Strife-based map and set the player's log in play, before and after a late join" });

export const CONFIGS = onSnapshots([{ name: "lan", players: 1, observers: 1 }]);

runScenarioIfMain(import.meta.url, () => ({ name: "netstrifelog", wad: buildStrifeLogPk3(), maps: ["MAP01"], configs: CONFIGS, judgeNetplay }), compareNetplay);
