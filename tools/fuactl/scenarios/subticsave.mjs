// [Doruk-Aksoy] Sub-tic speeds and minimums set by ACS through a savegame (features/subtic): exit 0 when the speeds and minimum runs ACS sets on one
// player, one weapon and one real imp read back the same after a save and a load, and the loaded Shotgun still fires at its own Fire speed and,
// with its own Select minimum at 0, rises at its own Select speed. A build that drops own minimums from saves reads the class's minimum and raises at
// stock speed.
//
// usage:  node scenarios/subticsave.mjs
import { UdmfMap, wad, mapLumps, pk3 } from "../src/udmf.mjs";
import { acsScripts, callFunc, AcsScript, PCD, SCRIPT } from "../src/acs.mjs";
import { runScenarioIfMain, compareEachLaunch, MUTE } from "../src/template.mjs";
import * as cap from "../src/capture.mjs";
import { readStretch, stretchFaults } from "./subticweapons.mjs";

const SET_ANIM_SPEED = 24120, GET_ANIM_SPEED = 24121, SET_MIN_ANIM_TICS = 24122, GET_MIN_ANIM_TICS = 24123;
export const STRINGS = ["Shotgun", "Shell", "Clip", "Fire", "Select", "Pistol", "Pain", "See", "sv", " "];
const S = Object.fromEntries(STRINGS.map((s, i) => [s, i]));
const IMP = 1, ONE = 65536, SAVE = "fuactl_subticsave.zds";
export const TRACE = 300;

// [Doruk-Aksoy] Each value ACS sets: on whom (tid 0 is the player, weapon names an item it holds), its phase, a speed or a minimum, and what it reads back.
export const VALUES = [
  { what: "the player's own Pain speed", tid: 0, phase: "Pain", min: false, set: ONE / 2, read: ONE / 2 },
  { what: "the player's own Pain minimum", tid: 0, phase: "Pain", min: true, set: 2 * ONE, read: 2 * ONE },
  { what: "the Shotgun's own Fire speed", tid: 0, weapon: "Shotgun", phase: "Fire", min: false, set: 2 * ONE, read: 2 * ONE },
  { what: "the Shotgun's own Select speed", tid: 0, weapon: "Shotgun", phase: "Select", min: false, set: 2 * ONE, read: 2 * ONE },
  { what: "the Shotgun's own Select minimum", tid: 0, weapon: "Shotgun", phase: "Select", min: true, set: 0, read: 0 },
  { what: "the Pistol's own Select minimum", tid: 0, weapon: "Pistol", phase: "Select", min: true, set: 3 * ONE, read: 3 * ONE },
  { what: "the imp's own See speed", tid: IMP, phase: "See", min: false, set: ONE / 2, read: ONE / 2 },
  { what: "the imp's own See minimum", tid: IMP, phase: "See", min: true, set: 2 * ONE, read: 2 * ONE },
];

// [Doruk-Aksoy] With both Select values loaded, one A_Raise the tic it shows and the other 15 at two a tic; with either lost, the stock 15.
export const STRETCH = { at: 0, run: ["use Shotgun"], weapon: "Shotgun", cycle: 37 / 2, flash: 7 / 2, raise: 8, why: "the loaded Shotgun" };

const give = (cls, n) => [PCD.PUSHNUMBER, S[cls], PCD.PUSHNUMBER, n, PCD.GIVEINVENTORY];
const target = (v) => (v.weapon ? [v.tid, S[v.weapon]] : v.tid ? [v.tid] : []);
const setOne = (v) => [...callFunc(v.min ? SET_MIN_ANIM_TICS : SET_ANIM_SPEED, [S[v.phase], v.set, ...target(v)]), PCD.DROP];
const printOne = (v) => [PCD.PUSHNUMBER, S[" "], PCD.PRINTSTRING, ...callFunc(v.min ? GET_MIN_ANIM_TICS : GET_ANIM_SPEED, [S[v.phase], ...target(v)]), PCD.PRINTNUMBER];
// [Doruk-Aksoy] 1: the Shotgun, ammo and every value; 2: every value read back on one line.
const SCRIPTS = [
  (at) => new AcsScript().emit(...give("Shotgun", 1), ...give("Shell", 50), ...give("Clip", 200), ...VALUES.flatMap(setOne), PCD.TERMINATE).words(at),
  (at) => new AcsScript().emit(PCD.BEGINPRINT, PCD.PUSHNUMBER, S.sv, PCD.PRINTSTRING, ...VALUES.flatMap(printOne), PCD.ENDLOG, PCD.TERMINATE).words(at),
];

export function buildSavePk3() {
  const m = new UdmfMap();
  m.room(0, 0, 768, 512, { heightfloor: 0, heightceiling: 256, texturefloor: "FLOOR4_8", textureceiling: "CEIL3_5", lightlevel: 192 },
    () => ({ side: { texturemiddle: "STARTAN2" } }));
  m.thing({ x: 96, y: 256, angle: 0, type: 1 });
  m.thing({ x: 640, y: 256, angle: 180, type: 3001, id: IMP });
  const behavior = acsScripts(SCRIPTS.map((code, i) => ({ code, type: SCRIPT.CLOSED, number: i + 1 })), STRINGS);
  return pk3([{ name: "maps/MAP01.wad", data: wad(mapLumps("MAP01", m, { behavior })) }]);
}

// [Doruk-Aksoy] Script 2's values from one log, or null when it logged none.
export function readValues(text) {
  const got = /(?:^|\n)sv((?: -?\d+)+)/.exec(String(text || ""));
  return got ? got[1].trim().split(" ").map(Number) : null;
}

// [Doruk-Aksoy] What is wrong with one read: no line, or each value off what it was set to.
export function valueFaults(when, read) {
  if (!read || read.length !== VALUES.length) return [`${when}, the values read ${read ? read.join(" ") : "nothing"}`];
  return VALUES.flatMap((v, i) => (read[i] === v.read ? [] : [`${when}, ${v.what} read ${read[i]}, not ${v.read}`]));
}

// [Doruk-Aksoy] Each tic's weapon layer (its owner and height) and flash layer (its tics left, null for none), as subticweapons reads them.
async function layersNow(c) {
  const layers = (await c.rpc("player.layers", {}))?.layers || [];
  const w = layers.find((l) => l.layer === 1), f = layers.find((l) => l.layer === 1000);
  return { owner: w?.owner ?? null, sy: w?.sy ?? null, flash: f && f.tics > 0 ? f.tics : null };
}

export async function judgeLaunch(c, inst, label) {
  const exec = (text) => cap.exec(c, text, { quietMs: 400 });
  await cap.waitTics(c, 5);
  await exec("puke 1");
  await cap.waitTics(c, 3);
  const faults = valueFaults("before the save", readValues(await exec("puke 2")));
  await exec(`save ${SAVE}`);
  await cap.waitTics(c, 10);
  await exec(`load ${SAVE}`);
  await cap.waitInLevel(c);
  await cap.waitTics(c, 5);
  faults.push(...valueFaults("after the load", readValues(await exec("puke 2"))));
  // [Doruk-Aksoy] Stepped a tic at a time with fire held, as subticweapons does, from the switch to the loaded Shotgun.
  await cap.exec(c, "+attack", { quietMs: 60 });
  await cap.exec(c, "fua_debug_holdtics 1", { quietMs: 60 });
  const rows = [];
  for (let t = 0; t < TRACE; t++) {
    if (t === STRETCH.at) for (const cmd of STRETCH.run) await cap.exec(c, cmd, { quietMs: 60 });
    await cap.stepTic(c);
    rows.push(await layersNow(c));
  }
  await cap.exec(c, "fua_debug_holdtics 0", { quietMs: 60 });
  await cap.exec(c, "-attack", { quietMs: 60 });
  faults.push(...stretchFaults(STRETCH, readStretch(rows, STRETCH.weapon, true)));
  return { line: faults.length ? `FAIL ${label}: ${faults.join("; ")}` : `PASS ${label}: the player's, the Shotgun's, the Pistol's and an imp's own speeds and minimums survived a savegame, and the loaded Shotgun fired and rose at them`, failed: faults.length ? 1 : 0 };
}

export const SIDES = [{ name: "vk", launchCvars: { ...MUTE, sv_nomonsters: 0 } }];

runScenarioIfMain(import.meta.url, () => ({ name: "subticsave", wad: buildSavePk3(), maps: ["MAP01"], sides: SIDES, judgeLaunch }), compareEachLaunch);
