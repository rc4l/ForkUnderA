// [Kaori-Chani] Things that set a variable once, run a client script that reads it and make an
// effect, then rest: exit 0 when a client that stood still through it, and one that joined after
// it, run each once, the script reading the value set.
//
// usage:  node scenarios/netleftonce.mjs
import { UdmfMap, wad, mapLumps, pk3 } from "../src/udmf.mjs";
import { acsScripts, callFunc, ACSF, PCD, SCRIPT, SCRIPTF } from "../src/acs.mjs";
import { runScenarioIfMain, compareNetplay } from "../src/template.mjs";
import * as cap from "../src/capture.mjs";
import { addPlayerStarts, result } from "../src/netacs.mjs";
import { addClient, readEngineLog, LEGACY_SERVER_CVARS, SNAP_SERVER_CVARS }
  from "../src/netplay.mjs";

// [Kaori-Chani] A stall of 112 tics, past the 64 a client makes up, and the tics the things' chains
// take from first to last, all of them in it.
export const STALL_MS = 3200, THINGS = 8, WAIT = 30, APART = 3, STEP = 4;
export const CHAIN_TICS = WAIT + APART * (THINGS - 1) + 3 * STEP, VALUE = 7;
const each = [...Array(THINGS).keys()], FIRST_TID = 50;
// [Kaori-Chani] Every other thing draws the same in every frame, so nothing but its state tells a
// mirror it is behind; the rest leave their spawn frame after a tic and rest in another picture.
export const DECORATE = each.map((k) => `
Actor ZxOnce${k} ${20700 + k}\n{\n  Radius 16\n  Height 56\n  var int user_x;\n  States\n  {
  Spawn:\n${k % 2 ? "    TROO A 1\n" : ""}    TROO A ${WAIT + APART * k}
  Chain:\n    TROO A ${STEP} A_SetUserVar("user_x", ${VALUE})
    TROO A ${STEP} A_ClientsideACSExecute("ZxOnceRead", ${k})
    TROO A ${STEP} A_SpawnItemEx("ZxOnceMark${k}", 0, 0, 0, 0, 0, 0, 0, SXF_CLIENTSIDE)
    TROO ${k % 2 ? "B" : "A"} -1\n    Stop
  Go:\n    TROO A ${WAIT + APART * k} A_SetUserVar("user_x", 0)\n    Goto Chain\n  }\n}
Actor ZxOnceMark${k}\n{\n  +CLIENTSIDEONLY\n  +NOINTERACTION\n  States\n  {\n  Spawn:
    TNT1 A 1\n    TNT1 A 5 A_Log("zxonce ${k} mark.")\n    Stop\n  }\n}`).join("\n");

const STRINGS = ["ZxOnceRead", "zxonce ", " read ", ".", "user_x", "Go"];
const str = (s) => [PCD.PUSHNUMBER, STRINGS.indexOf(s)], num = (n) => [PCD.PUSHNUMBER, n];
export const SCRIPTS = [
  { name: "ZxOnceRead", type: SCRIPT.CLOSED, args: 1, flags: SCRIPTF.CLIENTSIDE,
    code: [PCD.BEGINPRINT, ...str("zxonce "), PCD.PRINTSTRING, PCD.PUSHSCRIPTVAR, 0,
      PCD.PRINTNUMBER, ...str(" read "), PCD.PRINTSTRING,
      ...callFunc(ACSF.GetUserVariable, [0, STRINGS.indexOf("user_x")]), PCD.PRINTNUMBER,
      ...str("."), PCD.PRINTSTRING, PCD.ENDLOG, PCD.TERMINATE] },
  { number: 1, type: SCRIPT.CLOSED, code: [...each.flatMap((k) => [...num(FIRST_TID + k),
    ...str("Go"), ...num(1), PCD.SETACTORSTATE, PCD.DROP]), PCD.TERMINATE] },
];

export function buildLeftOncePk3() {
  const m = new UdmfMap();
  m.room(0, 0, 2048, 1024, { heightfloor: 0, heightceiling: 256, texturefloor: "FLOOR4_8",
    textureceiling: "CEIL3_5", lightlevel: 192 }, () => ({ side: { texturemiddle: "STARTAN2" } }));
  m.thing({ x: 900, y: 128, angle: 90, type: 1 });
  addPlayerStarts(m, [[1000, 128], [1100, 128], [1200, 128]]);
  each.forEach((k) => m.thing({ x: 200 + 200 * k, y: 700, angle: 270, type: 20700 + k,
    id: FIRST_TID + k }));
  return pk3([{ name: "maps/MAP01.wad",
    data: wad(mapLumps("MAP01", m, { behavior: acsScripts(SCRIPTS, STRINGS) })) },
  { name: "decorate.txt", data: DECORATE }]);
}

// [Kaori-Chani] Each thing's lines in a log, in order: the values its script read and its effects.
export const runsOf = (text) => each.map((k) => [...String(text ?? "")
  .matchAll(new RegExp(`zxonce ${k} (?:read (-?\\d+)|(mark))\\.`, "g"))].map((r) => r[2] ?? +r[1]));

// [Kaori-Chani] The things that didn't read the value and then make the effect, each once.
export function onceFaults(who, runs) {
  const right = [VALUE, "mark"].join();
  const off = runs.map((r, k) => [k, r]).filter(([, r]) => r.join() !== right);
  return off.length ? [`${who}: ${off.length} of ${runs.length} things weren't "${right}", such as `
    + `thing ${off[0][0]} "${off[0][1].join()}"`] : [];
}

export async function judgeNetplay(set, label) {
  const sc = set.server.c, [player] = set.clients;
  await cap.waitTics(sc, CHAIN_TICS + 35);
  const from = readEngineLog(player.inst).length;
  await cap.exec(sc, "puke 1", { quietMs: 60 });
  await cap.waitTics(sc, 5);
  await cap.exec(player.c, `fua_debug_framestall_us ${STALL_MS * 1000}`, { quietMs: 60 });
  await cap.exec(player.c, "fua_debug_framestall_us 0", { quietMs: 60 });
  await cap.waitTics(sc, CHAIN_TICS + 70);
  const stalled = runsOf(readEngineLog(player.inst).slice(from));
  const joiner = await addClient(set, { role: "player" });
  await cap.waitTics(sc, CHAIN_TICS + 70);
  const joined = runsOf(readEngineLog(joiner.inst));
  return result(label, [...onceFaults("the client that stood still", stalled),
    ...onceFaults("the client that joined", joined)],
  "both clients ran each thing's frames once, its script after its variable was set");
}

const base = { players: 1, observers: 0 };
export const CONFIGS = [
  { name: "legacy", ...base, serverCvars: { ...LEGACY_SERVER_CVARS } },
  { name: "snap3", ...base, serverCvars: { ...SNAP_SERVER_CVARS } },
  { name: "snap3threaded", ...base, threaded: true, serverCvars: { ...SNAP_SERVER_CVARS } },
];

runScenarioIfMain(import.meta.url, () => ({ name: "netleftonce", wad: buildLeftOncePk3(),
  maps: ["MAP01"], configs: CONFIGS, judgeNetplay }), compareNetplay);
