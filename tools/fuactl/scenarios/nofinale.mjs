// [Doruk-Aksoy] CHANGELEVEL_NOFINALE (features/mapinfo-per-level-finale), ours only since UZDoom has none: exit 0 when a ChangeLevel with it shows no cluster exit
// or enter text and no exittext of the map's own, also held and resumed through GAMEEVENT_FUA_LEVELEXIT, while the stats screen, the same change without
// it, the end of the game and the exits after it show what they did, and a server with two clients goes on as before. id24xfinale judges the ID24 finale.
//
// usage:  node scenarios/nofinale.mjs
import { UdmfMap, wad, mapLumps, pk3 } from "../src/udmf.mjs";
import { SPECIAL } from "../src/doomnums.mjs";
import { AcsScript, acsScripts, ACSF, callFunc, callSpecial, PCD, SCRIPT } from "../src/acs.mjs";
import { runScenarioIfMain, compareOfflineAndOnline, MUTE } from "../src/template.mjs";
import { addPlayerStarts, result, who } from "../src/netacs.mjs";
import { finaleReport, judgeInMap, press, readUntil } from "./id24xfinale.mjs";
import * as cap from "../src/capture.mjs";

export const NOINTERMISSION = 0x10, NOFINALE = 0x40000000;
const GAMEEVENT_FUA_LEVELEXIT = 1000;
const HELD = 0;	// the map variable that makes the event hold
const PUKE = { exit: 2, hold: 3, resume: 4, change: 10 };

// [Doruk-Aksoy] Where ChangeLevel can go, script PUKE.change + its place here taking the flags; "" ends the game.
export const TARGETS = ["ZXSIDE", "ZXENTER", "MAP06", ""];
// [Doruk-Aksoy] MAP01 and MAP06 keep Doom II's own MAPINFO, cluster 5, whose exit text a side map outside every cluster sets off.
export const MAPS = ["MAP01", "MAP06", "ZXSIDE", "ZXENTER", "ZXOWN"];
export const MAPINFO = `gameinfo { fua_levelexitevents = true }
map ZXSIDE "Side" { next = "MAP01" }
map ZXENTER "Enter" { next = "MAP01" cluster = 1001 }
map ZXOWN "Own" { next = "MAP01" cluster = 1002 exittext = "ZXSIDE", "ZX OWN TEXT" }
cluster 1001 { entertext = "ZX ENTER TEXT" }
cluster 1002 { }
`;

// [Doruk-Aksoy] EVENT (type, kind, source): an exit is held once script PUKE.hold has run.
export function eventScript() {
  return (at) => new AcsScript()
    .emit(PCD.PUSHSCRIPTVAR, 0, PCD.PUSHNUMBER, GAMEEVENT_FUA_LEVELEXIT, PCD.EQ, PCD.PUSHMAPVAR, HELD, PCD.ANDLOGICAL).jump(PCD.IFNOTGOTO, "end")
    .emit(PCD.PUSHNUMBER, 0, PCD.SETRESULTVALUE)
    .label("end").emit(PCD.TERMINATE).words(at);
}

export function buildNoFinalePk3() {
  const m = new UdmfMap();
  m.room(0, 0, 512, 512, { heightfloor: 0, heightceiling: 128, texturefloor: "FLOOR4_8", textureceiling: "CEIL3_5", lightlevel: 192 }, () => ({ side: { texturemiddle: "STARTAN2" } }));
  m.thing({ x: 256, y: 64, angle: 90, type: 1 });
  addPlayerStarts(m, [[128, 64], [384, 64], [256, 192]]);
  const closed = (number, code, args = 0) => ({ code: [...code, PCD.TERMINATE], type: SCRIPT.CLOSED, number, args });
  const behavior = acsScripts([
    { code: eventScript(), type: SCRIPT.EVENT, number: 1, args: 3 },
    closed(PUKE.exit, callSpecial(SPECIAL.Exit_Normal, [0])),
    closed(PUKE.hold, [PCD.PUSHNUMBER, 1, PCD.ASSIGNMAPVAR, HELD]),
    closed(PUKE.resume, [...callFunc(ACSF.fua_ResumeLevelExit, []), PCD.DROP]),
    ...TARGETS.map((_, i) => closed(PUKE.change + i, [PCD.PUSHNUMBER, i, PCD.PUSHNUMBER, 0, PCD.PUSHSCRIPTVAR, 0, PCD.PUSHNUMBER, -1, PCD.CHANGELEVEL], 1)),
  ], TARGETS);
  return pk3([...MAPS.map((name) => ({ name: `maps/${name}.wad`, data: wad(mapLumps(name, m, { behavior })) })), { name: "mapinfo.txt", data: MAPINFO }]);
}

export const changeTo = (target, flags) => `puke ${PUKE.change + TARGETS.indexOf(target)} ${flags}`;

// [Doruk-Aksoy] What a fua_finale report shows between two maps: the stats, a text, the ending's own screen, or null in a level.
export function screenOf(r) {
  if (r.gamestate === 1) return "stats";
  if (r.screen === "IntermissionScreenText") return "text";
  return r.screen ? "ending" : null;
}

// [Doruk-Aksoy] A map change is wrong when it showed other screens than wanted, in their order, or ended on another map; `to` null is the end of the game.
export function judgeChange({ what, want, to }, { shown, map }) {
  const faults = shown.join() === want.join() ? [] : [`${what}: showed ${shown.join(", ") || "nothing"}, not ${want.join(", ") || "nothing"}`];
  if (to && map !== to) faults.push(`${what}: ended on ${map}, not ${to}`);
  return faults;
}

const STAY = { hold: true };
// [Doruk-Aksoy] Each change in turn: from `from` (null goes on where the last one arrived), by `run`, held first with `hold`.
export const CASES = [
  { what: "NOINTERMISSION alone", from: "MAP01", run: changeTo("ZXSIDE", NOINTERMISSION), want: ["text"], to: "ZXSIDE" },
  { what: "both flags", from: "MAP01", run: changeTo("ZXSIDE", NOINTERMISSION | NOFINALE), want: [], to: "ZXSIDE" },
  { what: "both flags on to MAP06", from: null, run: changeTo("MAP06", NOINTERMISSION | NOFINALE), want: [], to: "MAP06" },
  { what: "MAP06's own exit after them", from: null, run: `puke ${PUKE.exit}`, want: ["stats", "text"], to: "MAP07" },
  { what: "no flag", from: "MAP01", run: changeTo("ZXSIDE", 0), want: ["stats", "text"], to: "ZXSIDE" },
  { what: "NOFINALE alone", from: "MAP01", run: changeTo("ZXSIDE", NOFINALE), want: ["stats"], to: "ZXSIDE" },
  { what: "held, NOINTERMISSION alone", from: "MAP01", run: changeTo("ZXSIDE", NOINTERMISSION), want: ["text"], to: "ZXSIDE", ...STAY },
  { what: "held, both flags", from: "MAP01", run: changeTo("ZXSIDE", NOINTERMISSION | NOFINALE), want: [], to: "ZXSIDE", ...STAY },
  { what: "an enter text", from: "MAP01", run: changeTo("ZXENTER", NOINTERMISSION), want: ["text"], to: "ZXENTER" },
  { what: "an enter text with NOFINALE", from: "MAP01", run: changeTo("ZXENTER", NOINTERMISSION | NOFINALE), want: [], to: "ZXENTER" },
  { what: "the map's own exittext", from: "ZXOWN", run: changeTo("ZXSIDE", NOINTERMISSION), want: ["text"], to: "ZXSIDE" },
  { what: "the map's own exittext with NOFINALE", from: "ZXOWN", run: changeTo("ZXSIDE", NOINTERMISSION | NOFINALE), want: [], to: "ZXSIDE" },
  { what: "the end of the game", from: "MAP01", run: changeTo("", NOINTERMISSION), want: ["text", "ending"], to: null },
  { what: "the end of the game with NOFINALE", from: "MAP01", run: changeTo("", NOINTERMISSION | NOFINALE), want: ["text", "ending"], to: null },
];

const exec = (c, text) => cap.exec(c, text, { quietMs: 60 });

// [Doruk-Aksoy] Reads the screens until the next map is played or the ending shows, pressing a key at each, which every one of them waits for.
async function watch(c, from) {
  const shown = [];
  const deadline = Date.now() + 20000;
  let r = await finaleReport(c);
  while (Date.now() < deadline) {
    const screen = screenOf(r);
    if (screen && shown.at(-1) !== screen) shown.push(screen);
    if (screen === "ending" || (!screen && r.gamestate === 0 && r.map !== from)) break;
    if (screen === "stats") { await exec(c, "+use"); await cap.waitTics(c, 2); await exec(c, "-use"); }
    if (screen === "text") await press(c);
    await cap.waitTics(c, 2);
    r = await finaleReport(c);
  }
  return { shown, map: r.map };
}

async function runCase(c, k) {
  if (k.from) await cap.exec(c, `map ${k.from}`, cap.SLOW_COMMAND);
  await cap.waitInLevel(c);
  await cap.waitTics(c, 5);
  const from = (await finaleReport(c)).map;
  if (k.hold) await exec(c, `puke ${PUKE.hold}`);
  await exec(c, k.run);
  if (k.hold) {
    await cap.waitTics(c, 35);
    const r = await finaleReport(c);
    if (r.map !== from || screenOf(r)) return [`${k.what}: the held exit did not hold`];
    await exec(c, `puke ${PUKE.resume}`);
  }
  return judgeChange(k, await watch(c, from));
}

export async function judgeLaunch(c, inst, label) {
  const faults = [];
  for (const k of CASES) faults.push(...await runCase(c, k));
  return result(label, faults, `${CASES.length} map changes showed the stats, texts and endings their flags ask for`);
}

// [Doruk-Aksoy] In a netgame no text shows between maps, and a flagged change takes the server and every client to the side map.
export async function judgeNetplay(set, label) {
  await cap.exec(set.server.c, changeTo("ZXSIDE", NOINTERMISSION | NOFINALE));
  const faults = [];
  for (const [m, name] of [[set.server, "the server"], ...set.clients.map((m) => [m, who(m)])])
    faults.push(...judgeInMap(await readUntil(m.c, (r) => r.map === "ZXSIDE" && r.gamestate === 0, 140), "ZXSIDE", name));
  return result(label, faults, "the server and both clients go on to the side map with no text");
}

export const SIDES = [{ name: "vk", launchCvars: MUTE }];
export const CONFIGS = [{ name: "lan", players: 2 }];

runScenarioIfMain(import.meta.url, () => ({ name: "nofinale", wad: buildNoFinalePk3(), maps: ["MAP01"], sides: SIDES, configs: CONFIGS, judgeLaunch, judgeNetplay }),
  compareOfflineAndOnline);
