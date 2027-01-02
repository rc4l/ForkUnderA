// [Kaori-Chani] Monsters that each act on a tic of their own of a loop, through two time freezes
// and their blinks: exit 0 when each acts once a loop on every client, none of them on a tic the
// server had held it on and then again as the freeze let it go.
//
// usage:  node scenarios/netfreezeacts.mjs
import { UdmfMap, wad, mapLumps, pk3 } from "../src/udmf.mjs";
import { acsScripts, AcsScript, callFunc, ACSF, PCD, SCRIPT, SCRIPTF } from "../src/acs.mjs";
import { SPECIAL } from "../src/doomnums.mjs";
import { runScenarioIfMain, compareNetplay } from "../src/template.mjs";
import * as cap from "../src/capture.mjs";
import { addPlayerStarts, who, result } from "../src/netacs.mjs";
import { readEngineLog, LEGACY_SERVER_CVARS, SNAP_SERVER_CVARS } from "../src/netplay.mjs";

// [Kaori-Chani] A loop's tics, with a monster for each, so every tic a freeze starts or blinks on
// is some monster's own.
export const PERIOD = 45;
// [Kaori-Chani] Past the 64 tics a wrong guess was once remembered, the last 128 blinking.
export const FREEZE_TICS = 240, FREEZES = 2;
// [Kaori-Chani] How far off its loop an act may come: a slow client's level runs fewer tics than
// the server's, and one made twice comes again within a few.
export const SLACK = 33;
// [Kaori-Chani] A client's packets come up to this late, so its clock is a few tics ahead at times.
export const JITTER_MS = 200;
const each = [...Array(PERIOD).keys()], CANARY_TID = 90, markOf = (k) => `ZxActMark${k}`;
export const DECORATE = `
Actor ZxActFreezer : PowerTimeFreezer\n{\n  Powerup.Duration ${FREEZE_TICS}\n}
Actor ZxActCanary 20799\n{\n  +CLIENTSIDEONLY\n  +NOINTERACTION\n  -NOTIMEFREEZE
  var int user_ran;\n  States\n  {\n  Spawn:
    TNT1 A 1 A_SetUserVar("user_ran", user_ran + 1)\n    Loop\n  }\n}
${each.map((k) => `Actor ZxAct${k} ${20700 + k}\n{\n  Radius 16\n  Height 56\n  States\n  {
  Spawn:\n    TROO A ${k + 1}\n  Act:
    TROO B 1 A_SpawnItemEx("${markOf(k)}", 0, 0, 0, 0, 0, 0, 0, SXF_CLIENTSIDE)
    TROO A ${PERIOD - 1}\n    Loop\n  }\n}
Actor ${markOf(k)}\n{\n  +CLIENTSIDEONLY\n  +NOINTERACTION\n  States\n  {\n  Spawn:\n    TNT1 A -1
    Stop\n  }\n}`).join("\n")}`;

const STRINGS = ["ZxActFreezer", "user_ran", "zxact ", " ", ...each.map(markOf)];
const S = (s) => STRINGS.indexOf(s), num = (n) => [PCD.PUSHNUMBER, n];
// [Kaori-Chani] A monster's new marks by the count of the tics this client's level ran, which a
// freeze holds as it does the monster.
const watchScript = (k) => (at) => new AcsScript().label("tic")
  .emit(...num(S(markOf(k))), ...num(0), PCD.THINGCOUNTNAME, PCD.ASSIGNSCRIPTVAR, 0)
  .label("each").emit(PCD.PUSHSCRIPTVAR, 0, PCD.PUSHSCRIPTVAR, 1, PCD.EQ)
  .jump(PCD.IFGOTO, "none")
  .emit(PCD.BEGINPRINT, ...num(S("zxact ")), PCD.PRINTSTRING, ...num(k), PCD.PRINTNUMBER,
    ...num(S(" ")), PCD.PRINTSTRING, ...callFunc(ACSF.GetUserVariable, [CANARY_TID, S("user_ran")]),
    PCD.PRINTNUMBER, PCD.ENDLOG, PCD.INCSCRIPTVAR, 1).jump(PCD.GOTO, "each")
  .label("none").emit(PCD.DELAYDIRECT, 1).jump(PCD.GOTO, "tic").words(at);
export const SCRIPTS = [
  { number: 1, type: SCRIPT.CLOSED, code: [...each.flatMap((k) => [...num(10 + k), ...num(0),
    PCD.LSPEC1 + 1, SPECIAL.ACS_ExecuteAlways]), PCD.TERMINATE] },
  { number: 2, type: SCRIPT.CLOSED, flags: SCRIPTF.NET,
    code: [...num(S("ZxActFreezer")), ...num(1), PCD.GIVEINVENTORY, PCD.TERMINATE] },
  ...each.map((k) => ({ number: 10 + k, type: SCRIPT.CLOSED, flags: SCRIPTF.CLIENTSIDE,
    code: watchScript(k) })),
];

export function buildFreezeActsPk3() {
  const m = new UdmfMap();
  m.room(0, 0, 2048, 1536, { heightfloor: 0, heightceiling: 256, texturefloor: "FLOOR4_8",
    textureceiling: "CEIL3_5", lightlevel: 192 }, () => ({ side: { texturemiddle: "STARTAN2" } }));
  m.thing({ x: 900, y: 128, angle: 90, type: 1 });
  addPlayerStarts(m, [[1000, 128], [1100, 128], [1200, 128]]);
  m.thing({ x: 64, y: 64, angle: 0, type: 20799, id: CANARY_TID });
  each.forEach((k) => m.thing({ x: 150 + 120 * (k % 15), y: 500 + 300 * Math.floor(k / 15),
    angle: 270, type: 20700 + k }));
  return pk3([{ name: "maps/MAP01.wad",
    data: wad(mapLumps("MAP01", m, { behavior: acsScripts(SCRIPTS, STRINGS) })) },
  { name: "decorate.txt", data: DECORATE }]);
}

// [Kaori-Chani] Each monster's acts in a log, by the tics its client's level had run.
export const actsOf = (text) => each.map((k) => [...String(text ?? "")
  .matchAll(new RegExp(`zxact ${k} (\\d+)`, "g"))].map((r) => Number(r[1])));

// [Kaori-Chani] The acts less than a loop after the one before, and the loops with none; a log's
// first tic is its watch's, whose marks were all made before it.
export function actFaults(acts) {
  const faults = [], off = { twice: [], missed: [] };
  acts.forEach((list, k) => {
    const own = list.filter((t) => t !== list[0]);
    if (own.length < 3) faults.push(`its monster ${k} acted ${own.length} times, under 3`);
    own.slice(1).forEach((t, i) => {
      const gap = t - own[i];
      if (gap < PERIOD - SLACK) off.twice.push(`${k} after ${gap}`);
      if (gap > PERIOD + SLACK) off.missed.push(`${k} after ${gap}`);
    });
  });
  if (off.twice.length) faults.push(`${off.twice.length} acts came again too soon, such as `
    + `monster ${off.twice[0]} tics`);
  if (off.missed.length) faults.push(`${off.missed.length} loops went without an act, such as `
    + `monster ${off.missed[0]} tics`);
  return faults;
}

export async function judgeNetplay(set, label) {
  const sc = set.server.c, player = set.clients[0];
  await cap.waitTics(sc, PERIOD);
  const froms = new Map(set.clients.map((m) => [m, readEngineLog(m.inst).length]));
  await cap.exec(sc, "puke 1", { quietMs: 100 });
  await cap.waitTics(sc, 2 * PERIOD);
  for (let k = 0; k < FREEZES; k++) {
    await cap.exec(player.c, "puke 2", { quietMs: 60 });
    await cap.waitTics(sc, FREEZE_TICS + 2 * PERIOD);
  }
  const faults = set.clients.flatMap((m) => actFaults(actsOf(readEngineLog(m.inst)
    .slice(froms.get(m)))).map((f) => `${who(m)}: ${f}`));
  return result(label, faults, `each of ${PERIOD} monsters acted once a loop on both clients`);
}

const base = { players: 1, observers: 1, jitter: `${JITTER_MS},${JITTER_MS}` };
export const CONFIGS = [
  { name: "legacy", ...base, serverCvars: { ...LEGACY_SERVER_CVARS } },
  { name: "snap3", ...base, serverCvars: { ...SNAP_SERVER_CVARS } },
  { name: "snap3threaded", ...base, threaded: true, serverCvars: { ...SNAP_SERVER_CVARS } },
];

runScenarioIfMain(import.meta.url, () => ({ name: "netfreezeacts", wad: buildFreezeActsPk3(),
  maps: ["MAP01"], configs: CONFIGS, judgeNetplay }), compareNetplay);
